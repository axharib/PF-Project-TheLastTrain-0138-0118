#include "util.h"
#include <iostream>
#include <cstdlib>
using namespace std;



// limits the number between max and min
int clampInt(int val, int minVal, int maxVal)
{
    if (val < minVal) {
        return minVal;
    }
    if (val > maxVal) {
        return maxVal;
    }
    return val;
}

// removes spaces from the start and end of text
void trimWhitespace(char* str)
{
    // skip spaces at the front
    int read_spot = 0;
    while (str[read_spot] == ' ') {
        read_spot++;
    }

    // slide the rest to the front, remember the last letter
    int write_spot = 0;
    int end_spot = 0;
    while (str[read_spot] != '\0') {
        str[write_spot] = str[read_spot];
        if (str[read_spot] != ' ') {
            end_spot = write_spot + 1;
        }
        read_spot++;
        write_spot++;
    }

    // cut off the spaces at the end
    str[end_spot] = '\0';
}

// true if both texts have exactly the same letters
bool stringEquals(const char* a, const char* b)
{
    int i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) {
            return false;
        }
        i++;
    }
    // both have to end at the same spot
    return a[i] == b[i];
}

// prints the title
void printHeader(const char* title)
{
    cout << "==============================\n";
    cout << title << "\n";
    cout << "==============================\n";
}

// clears the console (windows)
void clearScreen()
{
    system("cls");
}
