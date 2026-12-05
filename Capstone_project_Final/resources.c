#include "relief.h"

#include <limits.h>
#include <stdio.h>

const char *categoryName(Category category)
{
    switch (category) {
    case CAT_FOOD: return "Food";
    case CAT_WATER: return "Water";
    case CAT_MEDICAL: return "Medical";
    case CAT_SHELTER: return "Shelter";
    case CAT_CLOTHING: return "Clothing";
    case CAT_OTHER: return "Other";
    default: return "Unknown";
    }
}

void addOrUpdateResource(State *s)
{
    Resource resource = {0};
    Resource *existing;
    Resource *grown;
    unsigned additional;
    int category;

    if (!readInt("Resource code: ", 1, INT_MAX, &resource.resourceCode))
        return;
    existing = findResource(s, resource.resourceCode);
    if (existing != NULL) {
        printf("Restocking %s. Currently in stock: %u %s.\n",
               existing->resourceName, existing->availableQuantity, existing->unit);
        if (!readUInt("Quantity to add: ", 1, &additional))
            return;
        if (additional > UINT_MAX - existing->availableQuantity) {
            puts("New total would exceed the maximum quantity. Stock unchanged.");
            return;
        }
        existing->availableQuantity += additional;
        printf("New stock: %u %s.\n", existing->availableQuantity, existing->unit);
        return;
    }

    if (!readLine("Resource name: ", resource.resourceName, sizeof resource.resourceName))
        return;
    puts("Categories: 1 Food, 2 Water, 3 Medical, 4 Shelter, 5 Clothing, 6 Other");
    if (!readInt("Category: ", CAT_FOOD, CAT_OTHER, &category))
        return;
    resource.category = (Category)category;
    if (!readLine("Unit (e.g. litres, kits, packs): ", resource.unit, sizeof resource.unit) ||
        !readUInt("Starting quantity: ", 0, &resource.availableQuantity))
        return;

    grown = appendItem(s->resources, s->resourceCount, sizeof resource, &resource);
    if (grown == NULL) {
        puts("Not enough memory. Resource was not added.");
        return;
    }
    s->resources = grown;
    ++s->resourceCount;
    puts("Resource registered.");
}

void displayStock(const State *s)
{
    size_t i;

    puts("\nCurrent resource stock");
    if (s->resourceCount == 0) {
        puts("No resources registered.");
        return;
    }

    for (i = 0; i < s->resourceCount; ++i) {
        const Resource *r = &s->resources[i];
        printf("Code %d | %s | %s | %u %s\n", r->resourceCode,
               r->resourceName, categoryName(r->category), r->availableQuantity,
               r->unit);
    }
}
