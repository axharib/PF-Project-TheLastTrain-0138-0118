#include "logger.h"
#include "util.h"
#include <fstream>
#include <iostream>


#include <filesystem>
#include <cstring>
#include <cerrno>


using namespace std;

// save, load and the end-of-game summary

// writes the whole game into savegame.txt
bool saveGameStateToFile(const char* filename,
    int playerFloor, int playerRoom,
    int energy, int time, int score,
    const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
    const bool objectives[NUM_OBJECTIVES], int emergencyTripsLeft,
    const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
    const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    fstream save_file(filename, ios::out);
    if (!save_file.is_open()) {
        cout << "Error: could not save to " << filename << "\n";
        return false;
    }

    // player and stats
    save_file << "FLOOR " << playerFloor << "\n";
    save_file << "ROOM " << playerRoom << "\n";
    save_file << "ENERGY " << energy << "\n";
    save_file << "TIME " << time << "\n";
    save_file << "SCORE " << score << "\n";

    // bag: how many, then each item
    save_file << "INVENTORY " << inventoryCount;
    for (int i = 0; i < inventoryCount; i++) {
        save_file << " " << inventory[i];
    }
    save_file << "\n";

    save_file << "EMERGENCY_TRIPS " << emergencyTripsLeft << "\n";

    // all 16 goals as 1 or 0
    save_file << "OBJECTIVES";
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        save_file << " " << objectives[i];
    }
    save_file << "\n";

    // every room: how many items, then each item
    save_file << "ROOMS\n";
    for (int floor_index = 0; floor_index < NUM_FLOORS; floor_index++) {
        for (int room_index = 0; room_index < ROOMS_PER_FLOOR; room_index++) {
            int item_count = entityCounts[floor_index][room_index];
            save_file << "F" << floor_index + 1 << "-R" << room_index + 1 << " " << item_count;
            for (int i = 0; i < item_count; i++) {
                save_file << " " << roomEntities[floor_index][room_index][i];
            }
            save_file << "\n";
        }
    }

    save_file.close();
    return true;
}

// reads savegame.txt back in the same order it was saved
bool loadGameStateFromFile(const char* filename,
    int& playerFloor, int& playerRoom,
    int& energy, int& time, int& score,
    char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
    bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
    char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
    int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    fstream load_file(filename, ios::in);
    if (!load_file.is_open()) {
        cout << "No saved game found.\n";
        return false;
    }

    // read into temp copies first, so a broken file can't mess up the game
    char label[MAX_LINE_LEN];
    int temp_floor, temp_room, temp_energy, temp_time, temp_score;
    int temp_inventory_count, temp_trips;
    char temp_inventory[MAX_INVENTORY_CAPACITY];
    bool temp_objectives[NUM_OBJECTIVES];
    char temp_room_entities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM];
    int temp_entity_counts[NUM_FLOORS][ROOMS_PER_FLOOR];

    // each line is a label then a number, like "ENERGY 72"
    load_file >> label >> temp_floor;
    load_file >> label >> temp_room;
    load_file >> label >> temp_energy;
    load_file >> label >> temp_time;
    load_file >> label >> temp_score;
    load_file >> label >> temp_inventory_count;

    // stop now if anything is missing or impossible
    if (!load_file ||
        temp_floor < 1 || temp_floor > NUM_FLOORS ||
        temp_room < 1 || temp_room > ROOMS_PER_FLOOR ||
        temp_energy < 0 || temp_energy > MAX_ENERGY ||
        temp_time < 0 || temp_time > MAX_TIME ||
        temp_score < 0 ||
        temp_inventory_count < 0 || temp_inventory_count > MAX_INVENTORY_CAPACITY) {
        cout << "Save file is damaged.\n";
        return false;
    }

    // the bag items
    for (int i = 0; i < temp_inventory_count; i++) {
        load_file >> temp_inventory[i];
    }

    load_file >> label >> temp_trips;

    // the 16 goals
    load_file >> label;   // "OBJECTIVES"
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        int flag_value;
        load_file >> flag_value;
        temp_objectives[i] = (flag_value == 1);
    }

    // every room
    load_file >> label;   // "ROOMS"
    for (int floor_index = 0; floor_index < NUM_FLOORS; floor_index++) {
        for (int room_index = 0; room_index < ROOMS_PER_FLOOR; room_index++) {
            int item_count;
            load_file >> label >> item_count;   // like "F1-R4 2"
            if (!load_file || item_count < 0 || item_count > MAX_ENTITIES_PER_ROOM) {
                cout << "Save file is damaged.\n";
                return false;
            }
            temp_entity_counts[floor_index][room_index] = item_count;
            for (int i = 0; i < item_count; i++) {
                load_file >> temp_room_entities[floor_index][room_index][i];
            }
        }
    }

    // one last check for the parts read in loops
    if (!load_file || temp_trips < 0 || temp_trips > 3) {
        cout << "Save file is damaged.\n";
        return false;
    }
    load_file.close();

    // everything is fine, copy it into the real game
    playerFloor = temp_floor;
    playerRoom = temp_room;
    energy = temp_energy;
    time = temp_time;
    score = temp_score;
    emergencyTripsLeft = temp_trips;

    inventoryCount = temp_inventory_count;
    for (int i = 0; i < temp_inventory_count; i++) {
        inventory[i] = temp_inventory[i];
    }
    for (int i = 0; i < NUM_OBJECTIVES; i++) {
        objectives[i] = temp_objectives[i];
    }
    for (int floor_index = 0; floor_index < NUM_FLOORS; floor_index++) {
        for (int room_index = 0; room_index < ROOMS_PER_FLOOR; room_index++) {
            entityCounts[floor_index][room_index] = temp_entity_counts[floor_index][room_index];
            for (int i = 0; i < temp_entity_counts[floor_index][room_index]; i++) {
                roomEntities[floor_index][room_index][i] = temp_room_entities[floor_index][room_index][i];
            }
        }
    }

    return true;
}

// writes the end-of-game report
bool writeGameSummaryReport(const char* filename,
    int score, int remainingEnergy, int remainingTime,
    const bool objectives[NUM_OBJECTIVES], bool victory)
{
    fstream summary_file(filename, ios::out);
    if (!summary_file.is_open()) {
        cout << "Error: could not write summary to " << filename << "\n"
            << "  Reason : " << std::strerror(errno) << "\n"
            << "  Run dir: " << std::filesystem::current_path().string() << "\n";
        return false;
    }
    // names in the same order as state.h
    const char* objective_names[NUM_OBJECTIVES] = {
        "Master key collected",
        "Clue 4 found",
        "Clue 2 found",
        "Clue 7 found",
        "Cabinet unlocked",
        "Train key acquired",
        "Fuse collected",
        "Fuse installed",
        "Lift pass collected",
        "Lift 2 active",
        "Passenger rescued",
        "Cat carrier collected",
        "Cat secured",
        "Train prepared",
        "Mission won",
        "Mission failed"
    };

    summary_file << "===== THE LAST TRAIN: GAME SUMMARY =====\n";
    if (victory) {
        summary_file << "Result: VICTORY\n";
    }
    else {
        summary_file << "Result: DEFEAT\n";
    }
    summary_file << "Final score: " << score << " / 520\n";
    summary_file << "Energy left: " << remainingEnergy << "\n";
    summary_file << "Time left: " << remainingTime << "\n\n";

    // checklist, skipping won/failed (already shown above)
    summary_file << "Objectives:\n";
    int completed_count = 0;
    for (int i = 0; i < OBJ_MISSION_WON; i++) {
        if (objectives[i]) {
            summary_file << "[x] ";
            completed_count++;
        }
        else {
            summary_file << "[ ] ";
        }
        summary_file << objective_names[i] << "\n";
    }
    summary_file << "Completed: " << completed_count << " / " << OBJ_MISSION_WON << "\n";

    summary_file.close();

    return true;
}

