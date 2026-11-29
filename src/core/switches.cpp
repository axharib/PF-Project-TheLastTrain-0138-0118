#include "switches.h"
#include "physics.h"
#include "util.h"




bool canUseLift1(int fromFloor, int toFloor)
{
    if (fromFloor == 1 && toFloor == 2) {
        return true;
    }
    if (fromFloor == 2 && toFloor == 1) {
        return true;
    }
    return false;
}


bool canUseLift2(int fromFloor, int fromRoom, int toRoom, int toFloor,
    bool lift2Operational, int emergencyTripsLeft)
{
    // rejects all invalid connections possible
    if (fromRoom != 4 || toRoom != 4) {
        return false;
    }
    if (fromFloor != 2 && fromFloor != 4 && fromFloor != 5) {
        return false;
    }
    if (toFloor != 2 && toFloor != 4 && toFloor != 5) {
        return false;
    }
    if (fromFloor == toFloor) {
        return false;
    }

    // returns true if fixed, or still has emergency trips
    if (lift2Operational) {
        return true;
    }
    if (emergencyTripsLeft > 0) {
        return true;
    }
    return false;
}

// the floor 3 door opens if you carry the master key
bool unlockFloor3Door(const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount)
{
    return hasItem(inventory, inventoryCount, ENT_MASTER_KEY);
}

// installs the fuse in the control panel
bool installFuseControlPanel(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
    bool objectives[NUM_OBJECTIVES], int& score)
{
    // already installed
    if (objectives[OBJ_FUSE_INSTALLED]) {
        return false;
    }

    // take the fuse out of the bag (false if we don't have it)
    if (!removeItem(inventory, inventoryCount, ENT_FUSE)) {
        return false;
    }

    objectives[OBJ_FUSE_INSTALLED] = true;
    applyScoreDelta(score, SCORE_INSTALL_FUSE);
    return true;
}

// the code is right only with all 3 clues found and "427" typed
bool verifyCabinetCode(const char* enteredCode, const bool objectives[NUM_OBJECTIVES])
{
    if (!objectives[OBJ_CLUE_4] || !objectives[OBJ_CLUE_2] || !objectives[OBJ_CLUE_7]) {
        return false;
    }
    return stringEquals(enteredCode, "427");
}
