#ifndef RELIEF_H
#define RELIEF_H

#include <stdbool.h>
#include <stddef.h>
#include <limits.h>

typedef enum {
    CAT_FOOD = 1, CAT_WATER, CAT_MEDICAL, CAT_SHELTER, CAT_CLOTHING, CAT_OTHER
} Category;

typedef struct {
    int campId;
    char campName[50], location[60], contact[80];
    /* Family count is kept in sync with the registered Family records. */
    size_t familyCount;
} Camp;

typedef struct {
    int familyId, campId;
    char familyName[50];
} Family;

typedef struct {
    int volunteerId, campId;
    char volunteerName[50], contact[80];
} Volunteer;

typedef struct {
    int resourceCode;
    char resourceName[40], unit[15];
    Category category;
    unsigned availableQuantity;
} Resource;

typedef struct {
    int requirementId, campId, familyId, resourceCode;
    unsigned requestedQuantity, distributedQuantity;
} Distribution;

typedef struct {
    int requirementId, campId, familyId, resourceCode;
    unsigned quantity;
} Transaction;

typedef struct {
    Camp *camps;
    Family *families;
    Volunteer *volunteers;
    Resource *resources;
    Distribution *records;
    Transaction *transactions;
    size_t campCount, familyCount, volunteerCount, resourceCount, recordCount, transactionCount;
} State;

bool readLine(const char *prompt, char *out, size_t size);
bool readInt(const char *prompt, int min, int max, int *out);
bool readUInt(const char *prompt, unsigned min, unsigned *out);
void *appendItem(void *array, size_t count, size_t itemSize, const void *item);
void freeState(State *s);
bool validState(const State *s);
void refreshFamilyCounts(State *s);
const Camp *findCamp(const State *s, int id);
const Family *findFamily(const State *s, int id);
Resource *findResource(State *s, int code);

void addCamp(State *s);
void addFamily(State *s);
void addOrUpdateResource(State *s);
const char *categoryName(Category c);
void displayStock(const State *s);
void recordRequirement(State *s);
int distributeResource(Resource *resource, int quantity);
void distributeRequirement(State *s);
void displayPendingRequirements(const State *s);
void generateCampReport(const State *s);
void exportReliefReport(const State *s);
void displayReliefDashboard(const State *s);
bool saveRecords(const State *s);
bool loadRecords(State *s);

#endif
