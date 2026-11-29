#include "physics.h"
#include "util.h"

// movement checks, energy/time and the bag
// floors are 1-5 and rooms are 1-4 everywhere

// is there a door, window, stairs or lift between the two rooms?
// if yes, outConnType tells us which one
bool isDirectlyConnected(int fromF, int fromR, int toF, int toR,
    const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
    char& outConnType)
{
    outConnType = CONN_NONE;

    // same floor
    if (fromF == toF && (toR == fromR + 1 || toR == fromR - 1)) {
        int left_room = fromR;
        if (toR < left_room) {
            left_room = toR;
        }
        char link = horizontalConn[fromF - 1][left_room - 1];

        if (link == CONN_DOOR || link == CONN_WINDOW || link == CONN_LOCKED_DOOR) {
            outConnType = link;
            return true;
        }
        return false;   // wall or nothing
    }

    // stairs
    if (fromR == 1 && toR == 1) {
        if ((fromF == 1 && toF == 2) || (fromF == 2 && toF == 1) ||   // S1
            (fromF == 2 && toF == 3) || (fromF == 3 && toF == 2) ||   // S2
            (fromF == 4 && toF == 5) || (fromF == 5 && toF == 4)) {   // S3
            outConnType = CONN_STAIRCASE;
            return true;
        }
    }

    // lift 1
    if ((fromF == 1 && toF == 2) || (fromF == 2 && toF == 1)) {
        if ((fromR == 2 || fromR == 3) && (toR == 2 || toR == 3)) {
            outConnType = CONN_LIFT1;
            return true;
        }
    }

    // lift 2
    bool from_lift2_stop = (fromR == 4 && (fromF == 2 || fromF == 4 || fromF == 5));
    bool to_lift2_stop = (toR == 4 && (toF == 2 || toF == 4 || toF == 5));
    if (from_lift2_stop && to_lift2_stop && fromF != toF) {
        outConnType = CONN_LIFT2;
        return true;
    }

    return false;
}

// is this link valid to go through
bool canTraverse(char connType,
    const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
    int emergencyTripsLeft, bool lift2Operational)
{
    // always open
    if (connType == CONN_DOOR || connType == CONN_WINDOW ||
        connType == CONN_STAIRCASE || connType == CONN_LIFT1) {
        return true;
    }

    // locked door
    if (connType == CONN_LOCKED_DOOR) {
        return hasItem(inventory, inventoryCount, ENT_MASTER_KEY);
    }

    // lift 2 needs to be fixed, or an emergency trip left
    if (connType == CONN_LIFT2) {
        return lift2Operational || emergencyTripsLeft > 0;
    }

    return false;
}

// adds the changes to energy and time
void applyResourceDelta(int& energy, int& time, int deltaEnergy, int deltaTime)
{
    energy = clampInt(energy + deltaEnergy, 0, MAX_ENERGY);
    time = clampInt(time + deltaTime, 0, MAX_TIME);
}

// adds points
void applyScoreDelta(int& score, int deltaScore)
{
    score = score + deltaScore;
}

// true if the item is in the bag
bool hasItem(const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount, char itemSymbol)
{
    for (int i = 0; i < inventoryCount; i++) {
        if (inventory[i] == itemSymbol) {
            return true;
        }
    }
    return false;
}

// puts an item in the bag
bool addItem(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount, char itemSymbol)
{
    if (inventoryCount >= MAX_INVENTORY_CAPACITY) {
        return false;
    }
    inventory[inventoryCount] = itemSymbol;
    inventoryCount++;
    return true;
}

// takes an item out of the bag
bool removeItem(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount, char itemSymbol)
{
    // find it
    int found_at = -1;
    for (int i = 0; i < inventoryCount; i++) {
        if (inventory[i] == itemSymbol) {
            found_at = i;
            break;
        }
    }
    if (found_at == -1) {
        return false;
    }

    // move the rest of items to left to fill gap
    for (int i = found_at; i < inventoryCount - 1; i++) {
        inventory[i] = inventory[i + 1];
    }
    inventoryCount--;
    return true;
}
