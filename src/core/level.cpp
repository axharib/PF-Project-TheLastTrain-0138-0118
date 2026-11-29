#include "level.h"
#include "util.h"
#include <fstream>
#include <iostream>
using namespace std;

// Map parsing and start-room checks

// ---------------- ENTITY NAMES ----------------
// turns a symbol like '<' into "Master Key"
const char* getEntityName(char entitySymbol)
{
    switch (entitySymbol) {
    case ENT_MASTER_KEY:
        return "Master Key";
    case ENT_ENERGY_PACK:
        return "Energy Pack";
    case ENT_EMERGENCY_TOOLKIT:
        return "Emergency Toolkit";
    case ENT_CLUE_4:
        return "Clue Digit 4";
    case ENT_FUSE:
        return "Fuse";
    case ENT_CAT:
        return "Cat";
    case ENT_CONTROL_PANEL:
        return "Control Panel";
    case ENT_LIFT_PASS:
        return "Lift Pass";
    case ENT_PASSENGER:
        return "Injured Passenger";
    case ENT_MEDICAL_KIT:
        return "Medical Kit";
    case ENT_EMERGENCY_CARD:
        return "Emergency Access Card";
    case ENT_CLUE_2:
        return "Clue Digit 2";
    case ENT_CLUE_7:
        return "Clue Digit 7";
    case ENT_CABINET_TRAIN_KEY:
        return "Cabinet / Train Key";
    case ENT_CAT_CARRIER:
        return "Cat Carrier";
    case ENT_OBSERVATION_TOKEN:
        return "Observation Token";
    default:
        return "Unknown";
    }
}


// is the chosen start room a real room, and is the map loaded?
bool validateStartingRoom(int startFloor, int startRoom,
    const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1])
{
    // floor must be 1-5
    if (startFloor < 1 || startFloor > NUM_FLOORS) {
        cout << "That floor doesn't exist. Pick 1 to " << NUM_FLOORS << ".\n";
        return false;
    }

    // room must be 1-4
    if (startRoom < 1 || startRoom > ROOMS_PER_FLOOR) {
        cout << "That room doesn't exist. Pick 1 to " << ROOMS_PER_FLOOR << ".\n";
        return false;
    }

    // making sure the map actually got loaded
    bool map_has_links = false;
    for (int floor_index = 0; floor_index < NUM_FLOORS; floor_index++) {
        for (int gap_index = 0; gap_index < ROOMS_PER_FLOOR - 1; gap_index++) {
            if (horizontalConn[floor_index][gap_index] != CONN_NONE) {
                map_has_links = true;
            }
        }
    }
    if (!map_has_links) {
        cout << "The building map isn't loaded.\n";
        return false;
    }

    return true;
}

// reads initial-state.txt word by word (like "INITIAL_ENERGY: 100")
bool loadInitialState(const char* filename,
    int& playerFloor, int& playerRoom,
    int& energy, int& time, int& score,
    char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
    bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft)
{
    // open the file for reading
    fstream state_file(filename, ios::in);
    if (!state_file.is_open()) {
        cout << "Error: could not open " << filename << "\n";
        return false;
    }

    // clean slate first, nothing added before no energy no time 
    energy = INITIAL_ENERGY;
    time = INITIAL_TIME;
    score = INITIAL_SCORE;
    inventoryCount = 0;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) {
        inventory[i] = ENT_NONE;
    }
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        objectives[i] = false;
    }
    emergencyTripsLeft = 0;

    // 0 means that player chooses the floor and room to start with
    playerFloor = 0;
    playerRoom = 0;

    char setting_name[MAX_LINE_LEN];

    // read one word at a time and extracting the data 
    while (state_file >> setting_name) {

        if (stringEquals(setting_name, "INITIAL_ENERGY:")) {
            int number;
            state_file >> number;   // >> turns "100" into 100 for us
            if (!state_file || number <= 0 || number > MAX_ENERGY) {
                cout << "Bad INITIAL_ENERGY in " << filename << "\n";
                return false;
            }
            energy = number;
        }
        else if (stringEquals(setting_name, "INITIAL_TIME:")) {
            int number;
            state_file >> number;
            if (!state_file || number <= 0 || number > MAX_TIME) {
                cout << "Bad INITIAL_TIME in " << filename << "\n";
                return false;
            }
            time = number;
        }
        else if (stringEquals(setting_name, "INITIAL_SCORE:")) {
            int number;
            state_file >> number;
            if (!state_file || number < 0) {
                cout << "Bad INITIAL_SCORE in " << filename << "\n";
                return false;
            }
            score = number;
        }
        else if (stringEquals(setting_name, "START_ROOM:")) {
            // PLAYER_SELECTS = the player picks the room later
            char room_text[MAX_LINE_LEN];
            state_file >> room_text;
            if (room_text[0] == 'F' && room_text[2] == '-' &&
                room_text[3] == 'R' && room_text[5] == '\0') {
                playerFloor = room_text[1] - '0';
                playerRoom = room_text[4] - '0';
            }
        }
        else {
            // skip the other values which are not important all the others are extracted before
            char skip_value[MAX_LINE_LEN];
            state_file >> skip_value;
        }
    }

    state_file.close();
    return true;
}


// reads the ASCII drawing in building.txt
// fills the links between rooms and the items in every room
bool loadBuildingMap(const char* filename,
    char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
    char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
    int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    // open the file for reading
    fstream map_file(filename, ios::in);
    if (!map_file.is_open()) {
        cout << "Error: could not open " << filename << "\n";
        return false;
    }

    // clean slate: no links, empty rooms
    for (int floor_index = 0; floor_index < NUM_FLOORS; floor_index++) {
        for (int gap_index = 0; gap_index < ROOMS_PER_FLOOR - 1; gap_index++) {
            horizontalConn[floor_index][gap_index] = CONN_NONE;
        }
        for (int room_index = 0; room_index < ROOMS_PER_FLOOR; room_index++) {
            entityCounts[floor_index][room_index] = 0;
            for (int i = 0; i < MAX_ENTITIES_PER_ROOM; i++) {
                roomEntities[floor_index][room_index][i] = ENT_NONE;
            }
        }
    }

    // remembering  which floors we found
    bool floor_found[NUM_FLOORS] = { false };

    char name_line[MAX_LINE_LEN];
    char items_line[MAX_LINE_LEN];

    // read the file one line at a time
    while (map_file.getline(name_line, MAX_LINE_LEN)) {

        // look for room names like F3-R1 in this line
        int floor_number = 0;
        int room_spot[ROOMS_PER_FLOOR] = { -1, -1, -1, -1 };

        for (int i = 0; name_line[i] != '\0'; i++) {
            if (name_line[i] == 'F' &&
                name_line[i + 1] >= '1' && name_line[i + 1] <= '5' &&
                name_line[i + 2] == '-' &&
                name_line[i + 3] == 'R' &&
                name_line[i + 4] >= '1' && name_line[i + 4] <= '4') {

                floor_number = name_line[i + 1] - '0';
                int room_number = name_line[i + 4] - '0';
                room_spot[room_number - 1] = i;   // where this room's name starts
            }
        }

        // not a name line  skip it
        if (floor_number == 0) {
            continue;
        }

        // need all 4 rooms on the line 
        bool all_rooms_found = true;
        for (int room_index = 0; room_index < ROOMS_PER_FLOOR; room_index++) {
            if (room_spot[room_index] == -1) {
                all_rooms_found = false;
            }
        }
        if (!all_rooms_found) {
            continue;
        }

        int floor_index = floor_number - 1;

        //  the letter sits 2 spots before rooms 2, 3 and 4
        for (int gap_index = 0; gap_index < ROOMS_PER_FLOOR - 1; gap_index++) {
            char link = name_line[room_spot[gap_index + 1] - 2];

            if (link == CONN_DOOR || link == CONN_WINDOW ||
                link == CONN_LOCKED_DOOR || link == CONN_SOLID_WALL) {
                horizontalConn[floor_index][gap_index] = link;
            }
            else {
                horizontalConn[floor_index][gap_index] = CONN_NONE;   // like the "1" in L1
            }
        }

        // room 4 ends at the next '|' on the name line
        int last_room_end = room_spot[ROOMS_PER_FLOOR - 1];
        while (name_line[last_room_end] != '\0' && name_line[last_room_end] != '|') {
            last_room_end++;
        }

        // the items are on the very next line
        if (!map_file.getline(items_line, MAX_LINE_LEN)) {
            cout << "Error: items line missing for floor " << floor_number << "\n";
            return false;
        }

        // how long is the items line?
        int items_length = 0;
        while (items_line[items_length] != '\0') {
            items_length++;
        }

        // look inside each room's columns for items
        for (int room_index = 0; room_index < ROOMS_PER_FLOOR; room_index++) {

            int start_column = room_spot[room_index];
            int end_column;
            if (room_index < ROOMS_PER_FLOOR - 1) {
                end_column = room_spot[room_index + 1] - 2;
            }
            else {
                end_column = last_room_end;
            }

            for (int column = start_column; column < end_column && column < items_length; column++) {
                char thing = items_line[column];

                // making sure  anything that isn't a space or wall is an item
                if (thing != ' ' && thing != '|' && thing != '\r') {
                    int count = entityCounts[floor_index][room_index];
                    if (count < MAX_ENTITIES_PER_ROOM) {
                        roomEntities[floor_index][room_index][count] = thing;
                        entityCounts[floor_index][room_index]++;
                    }
                }
            }
        }

        floor_found[floor_index] = true;
    }

    map_file.close();

    // every floor must be in the file
    for (int floor_index = 0; floor_index < NUM_FLOORS; floor_index++) {
        if (!floor_found[floor_index]) {
            cout << "Error: floor " << floor_index + 1 << " is missing from " << filename << "\n";
            return false;
        }
    }

    return true;
}
