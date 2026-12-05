#include "relief.h"

#include <limits.h>
#include <stdio.h>

void addCamp(State *s)
{
    Camp camp = {0};
    Camp *grown;

    if (!readInt("Camp ID: ", 1, INT_MAX, &camp.campId))
        return;
    if (findCamp(s, camp.campId) != NULL) {
        puts("A camp with that ID already exists.");
        return;
    }
    if (!readLine("Camp name: ", camp.campName, sizeof camp.campName) ||
        !readLine("Location: ", camp.location, sizeof camp.location) ||
        !readLine("Contact: ", camp.contact, sizeof camp.contact))
        return;

    grown = appendItem(s->camps, s->campCount, sizeof camp, &camp);
    if (grown == NULL) {
        puts("Not enough memory. Camp was not added.");
        return;
    }
    s->camps = grown;
    ++s->campCount;
    puts("Camp added.");
}

void addFamily(State *s)
{
    Family family = {0};
    Family *grown;

    if (s->campCount == 0) {
        puts("Register a camp before adding families.");
        return;
    }
    if (!readInt("Family ID: ", 1, INT_MAX, &family.familyId))
        return;
    if (findFamily(s, family.familyId) != NULL) {
        puts("A family with that ID already exists.");
        return;
    }
    if (!readInt("Camp ID: ", 1, INT_MAX, &family.campId))
        return;
    if (findCamp(s, family.campId) == NULL) {
        puts("Camp not found. Family was not added.");
        return;
    }
    if (!readLine("Family name: ", family.familyName, sizeof family.familyName))
        return;

    grown = appendItem(s->families, s->familyCount, sizeof family, &family);
    if (grown == NULL) {
        puts("Not enough memory. Family was not added.");
        return;
    }
    s->families = grown;
    ++s->familyCount;
    refreshFamilyCounts(s);
    puts("Family added.");
}
