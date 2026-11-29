#include "simulator.h"
#include "physics.h"
#include "switches.h"
#include "logger.h"
#include "viewer_iface.h"
#include "level.h"
#include "util.h"
#include <iostream>
#include <iomanip>
using namespace std;

// the game loop and every command
// floors are 1-5 and rooms are 1-4 everywhere

// ---------------- WIN / LOSE ----------------
// true = game over (won or lost), false = keep playing
bool checkEndConditions(int energy, int time, const bool objectives[NUM_OBJECTIVES])
{
    // boarded the train = won
    if (objectives[OBJ_MISSION_WON]) {
        return true;
    }
    // out of energy or time = lost
    if (energy <= 0 || time <= 0) {
        return true;
    }
    return false;
}

// ---------------- MOVE ----------------
// moves the player if the rooms are linked and they're allowed through
bool handleMoveCommand(int targetFloor, int targetRoom,
    int& currentFloor, int& currentRoom,
    int& energy, int& time,
    const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
    const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
    int& emergencyTripsLeft, bool lift2Operational)
{
    // is the target a real room?
    if (targetFloor < 1 || targetFloor > NUM_FLOORS ||
        targetRoom < 1 || targetRoom > ROOMS_PER_FLOOR) {
        cout << "That room doesn't exist.\n";
        return false;
    }

    // is there a door, window, stairs or lift between them?
    char link_type;
    if (!isDirectlyConnected(currentFloor, currentRoom, targetFloor, targetRoom,
        horizontalConn, link_type)) {
        cout << "You can't get there from here.\n";
        return false;
    }

    // are we allowed through?
    if (!canTraverse(link_type, inventory, inventoryCount,
        emergencyTripsLeft, lift2Operational)) {
        if (link_type == CONN_LOCKED_DOOR) {
            cout << "The door is locked. You need the Master Key.\n";
        }
        else {
            cout << "Lift 2 is not working. Install the fuse and get the Lift Pass.\n";
        }
        return false;
    }

    // cost depends on how we move
    int energy_cost = COST_MOVE_ORDINARY_ENERGY;
    int time_cost = COST_MOVE_ORDINARY_TIME;
    if (link_type == CONN_WINDOW) {
        energy_cost = COST_MOVE_WINDOW_ENERGY;
        time_cost = COST_MOVE_WINDOW_TIME;
    }
    if (link_type == CONN_LIFT1 || link_type == CONN_LIFT2) {
        energy_cost = COST_MOVE_LIFT_ENERGY;
        time_cost = COST_MOVE_LIFT_TIME;
    }

    // lift 2 before it's fixed uses up one emergency trip
    if (link_type == CONN_LIFT2 && !lift2Operational) {
        emergencyTripsLeft--;
    }

    // pay and move
    applyResourceDelta(energy, time, energy_cost, time_cost);
    currentFloor = targetFloor;
    currentRoom = targetRoom;
    cout << "Moved to F" << currentFloor << "-R" << currentRoom
        << " (" << energy_cost << " energy, " << time_cost << " time)\n";
    return true;
}


// searches the room for clue digits
bool handleInspectCommand(int currentFloor, int currentRoom,
    int& energy, int& time,
    const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
    int entityCount,
    bool objectives[NUM_OBJECTIVES], int& score)
{
    // inspecting room costs energy and time
    applyResourceDelta(energy, time, COST_INSPECT_ENERGY, COST_INSPECT_TIME);
    cout << "You search the room...\n";

    int floor_index = currentFloor - 1;
    int room_index = currentRoom - 1;
    bool found_clue = false;

    for (int i = 0; i < entityCount; i++) {
        char thing = roomEntities[floor_index][room_index][i];

        // each clue only counts the first time
        if (thing == ENT_CLUE_4 && !objectives[OBJ_CLUE_4]) {
            objectives[OBJ_CLUE_4] = true;
            applyScoreDelta(score, SCORE_CLUE_FOUND);
            cout << "You found clue digit 4!\n";
            found_clue = true;
        }
        if (thing == ENT_CLUE_2 && !objectives[OBJ_CLUE_2]) {
            objectives[OBJ_CLUE_2] = true;
            applyScoreDelta(score, SCORE_CLUE_FOUND);
            cout << "You found clue digit 2!\n";
            found_clue = true;
        }
        if (thing == ENT_CLUE_7 && !objectives[OBJ_CLUE_7]) {
            objectives[OBJ_CLUE_7] = true;
            applyScoreDelta(score, SCORE_CLUE_FOUND);
            cout << "You found clue digit 7!\n";
            found_clue = true;
        }
    }

    if (!found_clue) {
        cout << "No new clues here.\n";
    }
    return true;
}


// picks up an item from the room
bool handleCollectCommand(char itemSymbol, int currentFloor, int currentRoom,
    int& energy, int& time, int& score,
    char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
    int& entityCount,
    char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
    bool objectives[NUM_OBJECTIVES])
{
    int floor_index = currentFloor - 1;
    int room_index = currentRoom - 1;

    // is it in the room
    int found_at = -1;
    for (int i = 0; i < entityCount; i++) {
        if (roomEntities[floor_index][room_index][i] == itemSymbol) {
            found_at = i;
            break;
        }
    }
    if (found_at == -1) {
        cout << "That item isn't here.\n";
        return false;
    }

    // can you carry it
    if (itemSymbol == ENT_CAT || itemSymbol == ENT_PASSENGER ||
        itemSymbol == ENT_CONTROL_PANEL || itemSymbol == ENT_CABINET_TRAIN_KEY ||
        itemSymbol == ENT_CLUE_4 || itemSymbol == ENT_CLUE_2 || itemSymbol == ENT_CLUE_7) {
        cout << "You can't pick that up.\n";
        return false;
    }

    // energy packs, the toolkit and the token are used straight away
    bool is_bonus = (itemSymbol == ENT_ENERGY_PACK || itemSymbol == ENT_EMERGENCY_TOOLKIT ||
        itemSymbol == ENT_OBSERVATION_TOKEN);

    // everything else goes in the bag
    if (!is_bonus && inventoryCount >= MAX_INVENTORY_CAPACITY) {
        cout << "Your bag is full.\n";
        return false;
    }

    // pay for the pickup
    applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);

    // take it out of the room (slide the rest left)
    for (int i = found_at; i < entityCount - 1; i++) {
        roomEntities[floor_index][room_index][i] = roomEntities[floor_index][room_index][i + 1];
    }
    entityCount--;

    // bonus or bag
    if (itemSymbol == ENT_ENERGY_PACK) {
        applyResourceDelta(energy, time, BONUS_ENERGY_PACK, 0);
        cout << "Energy pack used: +25 energy!\n";
        return true;
    }
    if (itemSymbol == ENT_EMERGENCY_TOOLKIT) {
        applyResourceDelta(energy, time, BONUS_EMERGENCY_TOOLKIT, 0);
        cout << "Emergency toolkit used: +15 energy!\n";
        return true;
    }
    if (itemSymbol == ENT_OBSERVATION_TOKEN) {
        applyResourceDelta(energy, time, 0, BONUS_OBSERVATION_TOKEN);
        cout << "Observation token used: +15 time!\n";
        return true;
    }
    addItem(inventory, inventoryCount, itemSymbol);

    // score added if applicable
    if (itemSymbol == ENT_MASTER_KEY) {
        objectives[OBJ_MASTER_KEY] = true;
        applyScoreDelta(score, SCORE_KEY_COLLECT);
    }
    if (itemSymbol == ENT_FUSE) {
        objectives[OBJ_FUSE_COLLECTED] = true;
    }
    if (itemSymbol == ENT_LIFT_PASS) {
        objectives[OBJ_LIFT_PASS] = true;
        applyScoreDelta(score, SCORE_LIFT_PASS);
    }
    if (itemSymbol == ENT_CAT_CARRIER) {
        objectives[OBJ_CAT_CARRIER] = true;
    }

    cout << "Picked up: " << getEntityName(itemSymbol) << "\n";
    return true;
}


// uses an item from the bag in the right room
bool handleUseCommand(char itemSymbol, int currentFloor, int currentRoom,
    int& energy, int& time, int& score,
    char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
    bool objectives[NUM_OBJECTIVES])
{
    if (!hasItem(inventory, inventoryCount, itemSymbol)) {
        cout << "You don't have that.\n";
        return false;
    }

    // fuse goes in the control panel in F3-R4
    if (itemSymbol == ENT_FUSE) {
        if (currentFloor != 3 || currentRoom != 4) {
            cout << "The control panel is in F3-R4.\n";
            return false;
        }
        installFuseControlPanel(inventory, inventoryCount, objectives, score);
        cout << "Fuse installed in the control panel!\n";
    }
    // medical kit saves the passenger in F4-R1
    else if (itemSymbol == ENT_MEDICAL_KIT) {
        if (currentFloor != 4 || currentRoom != 1) {
            cout << "The injured passenger is in F4-R1.\n";
            return false;
        }
        removeItem(inventory, inventoryCount, ENT_MEDICAL_KIT);
        objectives[OBJ_PASSENGER_RESCUED] = true;
        applyScoreDelta(score, SCORE_RESCUE_PASSENGER);
        cout << "You treated the passenger. They're safe!\n";
    }
    // cat carrier secures the cat in F3-R3
    else if (itemSymbol == ENT_CAT_CARRIER) {
        if (currentFloor != 3 || currentRoom != 3) {
            cout << "The cat is in F3-R3.\n";
            return false;
        }
        removeItem(inventory, inventoryCount, ENT_CAT_CARRIER);
        objectives[OBJ_CAT_SECURED] = true;
        applyScoreDelta(score, SCORE_SECURE_CAT);
        cout << "The cat is safe in the carrier!\n";
    }
    else {
        cout << "You can't use that here.\n";
        return false;
    }

    // a successful use costs
    applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
    return true;
}


// opens the cabinet in F5-R1 with code 427 and gives the train key
bool handleUnlockCabinetCommand(const char* code, int currentFloor, int currentRoom,
    bool objectives[NUM_OBJECTIVES], int& score,
    char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
    int& entityCount)
{
    if (currentFloor != 5 || currentRoom != 1) {
        cout << "There's no cabinet here.\n";
        return false;
    }
    if (objectives[OBJ_CABINET_UNLOCKED]) {
        cout << "The cabinet is already open.\n";
        return false;
    }
    if (!verifyCabinetCode(code, objectives)) {
        cout << "It stays locked. You need all 3 clues and the right code.\n";
        return false;
    }

    // open it and remove the key from bag
    objectives[OBJ_CABINET_UNLOCKED] = true;
    applyScoreDelta(score, SCORE_CABINET_UNLOCK);
    objectives[OBJ_TRAIN_KEY] = true;
    applyScoreDelta(score, SCORE_TRAIN_KEY);

    // take the cabinet out of the room
    for (int i = 0; i < entityCount; i++) {
        if (roomEntities[4][0][i] == ENT_CABINET_TRAIN_KEY) {
            for (int j = i; j < entityCount - 1; j++) {
                roomEntities[4][0][j] = roomEntities[4][0][j + 1];
            }
            entityCount--;
            break;
        }
    }

    cout << "Cabinet opened! You got the Train Key.\n";
    return true;
}

// ---------------- GAME LOOP ----------------
void runSimulation(int& playerFloor, int& playerRoom,
    int& energy, int& time, int& score,
    char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
    bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
    char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
    char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
    int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    const char* save_file_name = "out/savegame.txt";
    const char* summary_file_name = "out/game_summary.txt";

    // ---- start menu: new game or load ----
    cout << "1. New game\n";
    cout << "2. Load saved game\n";
    cout << "Choose: ";
    int menu_choice = 0;
    cin >> menu_choice;
    if (!cin) {
        return;   // no input at all
    }

    bool loaded_save = false;
    if (menu_choice == 2) {
        loaded_save = loadGameStateFromFile(save_file_name, playerFloor, playerRoom,
            energy, time, score, inventory, inventoryCount,
            objectives, emergencyTripsLeft,
            roomEntities, entityCounts);
        if (loaded_save) {
            cout << "Game loaded! Welcome back.\n";
        }
        else {
            cout << "Starting a new game instead.\n";
        }
    }

    // ---- new game: pick a start room ----
    // floor 0 means the start file said PLAYER_SELECTS
    if (!loaded_save &&
        (playerFloor == 0 || !validateStartingRoom(playerFloor, playerRoom, horizontalConn))) {
        bool room_ok = false;
        while (!room_ok) {
            cout << "Pick your starting room (e.g. F1-R1): ";
            char room_text[MAX_NAME_LEN];
            if (!(cin >> setw(MAX_NAME_LEN) >> room_text)) {
                return;   // input ended
            }
            // does it look like F1-R1?
            if (room_text[0] == 'F' && room_text[2] == '-' &&
                room_text[3] == 'R' && room_text[5] == '\0') {
                playerFloor = room_text[1] - '0';
                playerRoom = room_text[4] - '0';
                room_ok = validateStartingRoom(playerFloor, playerRoom, horizontalConn);
            }
            else {
                cout << "Type it like F1-R1.\n";
            }
        }
    }

    cout << "Type 'help' to see the commands.\n";

    bool quit_game = false;

    // ---- the game loop ----
    while (!checkEndConditions(energy, time, objectives) && !quit_game) {

        // lift 2 works once the fuse is in and you have the pass
        if (objectives[OBJ_FUSE_INSTALLED] && objectives[OBJ_LIFT_PASS]) {
            objectives[OBJ_LIFT2_ACTIVE] = true;
        }
        bool lift2_operational = objectives[OBJ_LIFT2_ACTIVE];

        int room_item_count = entityCounts[playerFloor - 1][playerRoom - 1];

        // show the screen
        renderDashboard(playerFloor, playerRoom, energy, time, score,
            inventory, inventoryCount, emergencyTripsLeft);
        renderRoomDetails(playerFloor, playerRoom, roomEntities, room_item_count);

        // read the command word
        cout << "> ";
        char command[MAX_NAME_LEN];
        if (!(cin >> setw(MAX_NAME_LEN) >> command)) {
            break;   // input ended
        }

        if (stringEquals(command, "move")) {
            char room_text[MAX_NAME_LEN];
            cin >> setw(MAX_NAME_LEN) >> room_text;
            // does it look like F1-R2?
            if (room_text[0] == 'F' && room_text[2] == '-' &&
                room_text[3] == 'R' && room_text[5] == '\0') {
                int target_floor = room_text[1] - '0';
                int target_room = room_text[4] - '0';
                handleMoveCommand(target_floor, target_room, playerFloor, playerRoom,
                    energy, time, horizontalConn, inventory, inventoryCount,
                    emergencyTripsLeft, lift2_operational);
            }
            else {
                cout << "Type it like: move F1-R2\n";
            }
        }
        else if (stringEquals(command, "inspect")) {
            handleInspectCommand(playerFloor, playerRoom, energy, time,
                roomEntities, room_item_count, objectives, score);
        }
        else if (stringEquals(command, "collect")) {
            char item_symbol;
            cin >> item_symbol;
            bool collected = handleCollectCommand(item_symbol, playerFloor, playerRoom,
                energy, time, score, roomEntities,
                entityCounts[playerFloor - 1][playerRoom - 1],
                inventory, inventoryCount, objectives);
            // the emergency card gives 3 lift 2 trips
            if (collected && item_symbol == ENT_EMERGENCY_CARD) {
                emergencyTripsLeft = 3;
                cout << "You can now ride Lift 2 three times before it's fixed.\n";
            }
        }
        else if (stringEquals(command, "use")) {
            char item_symbol;
            cin >> item_symbol;
            handleUseCommand(item_symbol, playerFloor, playerRoom, energy, time, score,
                inventory, inventoryCount, objectives);
        }
        else if (stringEquals(command, "unlock")) {
            char code[MAX_NAME_LEN];
            cin >> setw(MAX_NAME_LEN) >> code;
            bool unlocked = handleUnlockCabinetCommand(code, playerFloor, playerRoom,
                objectives, score, roomEntities,
                entityCounts[playerFloor - 1][playerRoom - 1]);
            // opening the cabinet is a puzzle action, so it costs
            if (unlocked) {
                applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
            }
        }
        else if (stringEquals(command, "board")) {
            // the final step: must be on the platform with everything done
            if (playerFloor != 5 || playerRoom != 2) {
                cout << "The train is at F5-R2.\n";
            }
            else if (!objectives[OBJ_PASSENGER_RESCUED] || !objectives[OBJ_CAT_SECURED] ||
                !objectives[OBJ_TRAIN_KEY]) {
                cout << "You still need to rescue the passenger, secure the cat "
                    << "and get the Train Key.\n";
            }
            else {
                applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
                objectives[OBJ_TRAIN_PREPARED] = true;
                applyScoreDelta(score, SCORE_PREPARE_TRAIN);
                objectives[OBJ_MISSION_WON] = true;
                applyScoreDelta(score, SCORE_MISSION_VICTORY);
                cout << "You start the train and pull away with everyone on board!\n";
            }
        }
        else if (stringEquals(command, "map")) {
            renderAsciiBuilding(playerFloor, playerRoom);
        }
        else if (stringEquals(command, "goals")) {
            renderObjectivesChecklist(objectives);
        }
        else if (stringEquals(command, "save")) {
            if (saveGameStateToFile(save_file_name, playerFloor, playerRoom,
                energy, time, score, inventory, inventoryCount,
                objectives, emergencyTripsLeft,
                roomEntities, entityCounts)) {
                cout << "Game saved!\n";
            }
        }
        else if (stringEquals(command, "load")) {
            if (loadGameStateFromFile(save_file_name, playerFloor, playerRoom,
                energy, time, score, inventory, inventoryCount,
                objectives, emergencyTripsLeft,
                roomEntities, entityCounts)) {
                cout << "Game loaded!\n";
            }
        }
        else if (stringEquals(command, "help")) {
            cout << "Commands:\n";
            cout << "  move F1-R2     go to a room\n";
            cout << "  inspect        search this room\n";
            cout << "  collect <      pick up an item by its symbol\n";
            cout << "  use *          use an item (fuse *, medical kit %, cat carrier @)\n";
            cout << "  unlock <code>  open the cabinet\n";
            cout << "  board          board the train at F5-R2\n";
            cout << "  map            show the building\n";
            cout << "  goals          show the checklist\n";
            cout << "  save / load    save or load the game\n";
            cout << "  quit           leave the game\n";
        }
        else if (stringEquals(command, "quit")) {
            quit_game = true;
        }
        else {
            cout << "Unknown command. Type 'help'.\n";
            // throw away the rest of the typed line
            char junk[MAX_LINE_LEN];
            cin.getline(junk, MAX_LINE_LEN);
        }

        // ran out before winning = mission failed
        if (!objectives[OBJ_MISSION_WON] && (energy <= 0 || time <= 0)) {
            objectives[OBJ_MISSION_FAILED] = true;
        }
    }

    // ---- game over ----
    cout << "\n===========================================\n";
    if (objectives[OBJ_MISSION_WON]) {
        cout << "        MISSION COMPLETE!\n";
    }
    else if (energy <= 0) {
        cout << "   OUT OF ENERGY - MISSION FAILED\n";
    }
    else if (time <= 0) {
        cout << "   OUT OF TIME - MISSION FAILED\n";
    }
    else {
        cout << "        GAME ENDED\n";
    }
    cout << "===========================================\n";
    cout << "Final score : " << score << " / 520\n";
    cout << "Energy left : " << energy << "\n";
    cout << "Time left   : " << time << "\n";

    if (writeGameSummaryReport(summary_file_name, score, energy, time,
        objectives, objectives[OBJ_MISSION_WON])) {
        cout << "Summary saved to " << summary_file_name << "\n";
    }

}
