#include "relief.h"

#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    int id;
    const char *name;
    size_t open;
} CampDemand;

static int compareCampDemand(const void *left, const void *right)
{
    const CampDemand *a = left;
    const CampDemand *b = right;

    if (a->open > b->open)
        return -1;
    if (a->open < b->open)
        return 1;
    return (a->id > b->id) - (a->id < b->id);
}

void displayReliefDashboard(const State *s)
{
    size_t i, j, open = 0, shortageItems = 0;
    CampDemand *ranking;

    for (i = 0; i < s->recordCount; ++i)
        if (s->records[i].requestedQuantity > s->records[i].distributedQuantity)
            ++open;

    puts("\nRelief dashboard");
    printf("Camps: %zu | Families: %zu | Volunteers: %zu | Resource types: %zu\n",
           s->campCount, s->familyCount, s->volunteerCount, s->resourceCount);
    printf("Requirements: %zu (%zu open, %zu fulfilled) | Distribution transactions: %zu\n",
           s->recordCount, open, s->recordCount - open, s->transactionCount);

    puts("\nStock, distributions, pending demand and shortages by resource");
    if (s->resourceCount == 0)
        puts("No resources registered.");
    for (i = 0; i < s->resourceCount; ++i) {
        const Resource *resource = &s->resources[i];
        uintmax_t demand = 0, distributed = 0;
        uintmax_t shortage;
        bool overflow = false, distributedOverflow = false;
        for (j = 0; j < s->recordCount; ++j) {
            const Distribution *r = &s->records[j];
            unsigned remaining;
            if (r->resourceCode != resource->resourceCode) continue;
            if (UINTMAX_MAX - distributed < r->distributedQuantity) {
                distributed = UINTMAX_MAX;
                distributedOverflow = true;
            } else distributed += r->distributedQuantity;
            remaining = r->requestedQuantity - r->distributedQuantity;
            if (UINTMAX_MAX - demand < remaining) {
                demand = UINTMAX_MAX;
                overflow = true;
            } else demand += remaining;
        }
        shortage = demand > resource->availableQuantity
                   ? demand - resource->availableQuantity : 0;
        if (shortage > 0 || overflow) ++shortageItems;
        printf("%d %s (%s) | Stock: %u %s | Distributed: %s%" PRIuMAX
               " %s | Pending: %s%" PRIuMAX
               " %s | Shortfall: %s%" PRIuMAX " %s\n",
               resource->resourceCode, resource->resourceName,
               categoryName(resource->category), resource->availableQuantity,
               resource->unit, distributedOverflow ? "at least " : "", distributed,
               resource->unit, overflow ? "at least " : "", demand,
               resource->unit, overflow ? "at least " : "", shortage, resource->unit);
    }

    printf("Resource types with shortages: %zu\n", shortageItems);
    puts("\nCamp ranking: open requirements, most first (ties: lower camp ID first)");
    if (s->campCount == 0) {
        puts("No camps registered.");
        return;
    }
    if (s->campCount > SIZE_MAX / sizeof *ranking ||
        (ranking = malloc(s->campCount * sizeof *ranking)) == NULL) {
        puts("Not enough memory to calculate camp ranking.");
        return;
    }
    for (i = 0; i < s->campCount; ++i) {
        ranking[i].id = s->camps[i].campId;
        ranking[i].name = s->camps[i].campName;
        ranking[i].open = 0;
        for (j = 0; j < s->recordCount; ++j) {
            const Distribution *r = &s->records[j];
            if (r->campId == ranking[i].id &&
                r->requestedQuantity > r->distributedQuantity)
                ++ranking[i].open;
        }
    }
    qsort(ranking, s->campCount, sizeof *ranking, compareCampDemand);
    if (ranking[0].open)
        printf("Camp with most open requirements: %s (ID %d)\n", ranking[0].name, ranking[0].id);
    else puts("No camp has open requirements.");
    for (i = 0; i < s->campCount; ++i)
        printf("%zu. Camp %d (%s): %zu open\n", i + 1, ranking[i].id,
               ranking[i].name, ranking[i].open);
    free(ranking);
}
