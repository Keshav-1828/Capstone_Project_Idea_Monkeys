#include "relief.h"

#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool readLine(const char *prompt, char *out, size_t size)
{
    char buffer[256];
    char *start, *end;
    int ch;
    fputs(prompt, stdout);
    fflush(stdout);
    if (!fgets(buffer, sizeof buffer, stdin)) return false;

    if (!strchr(buffer, '\n') && !feof(stdin)) {
        while ((ch = getchar()) != '\n' && ch != EOF) {}
        puts("Input is too long.");
        return false;
    }
    start = buffer;
    while (isspace((unsigned char)*start)) ++start;
    end = start + strlen(start);
    while (end > start && isspace((unsigned char)end[-1])) --end;
    *end = '\0';
    for (const char *p = start; *p; ++p) {
        if ((unsigned char)*p < 32 || (unsigned char)*p == 127 || *p == '|') {
            puts("Use plain text without the | character.");
            return false;
        }
    }
    if (!*start || strlen(start) >= size) {
        printf("Enter 1 to %zu characters.\n", size - 1);
        return false;
    }
    memcpy(out, start, strlen(start) + 1);
    return true;
}

bool readInt(const char *prompt, int min, int max, int *out)
{
    char buffer[64], *end;
    intmax_t n;
    if (!readLine(prompt, buffer, sizeof buffer)) return false;
    errno = 0;
    n = strtoimax(buffer, &end, 10);
    if (errno == ERANGE || end == buffer || *end || n < min || n > max) {
        printf("Enter a whole number from %d to %d.\n", min, max);
        return false;
    }
    *out = (int)n;
    return true;
}

bool readUInt(const char *prompt, unsigned min, unsigned *out)
{
    char buffer[64], *end;
    uintmax_t n;
    if (!readLine(prompt, buffer, sizeof buffer)) return false;
    errno = 0;
    n = strtoumax(buffer, &end, 10);
    if (buffer[0] == '-' || errno == ERANGE || end == buffer || *end ||
        n < min || n > UINT_MAX) {
        printf("Enter a whole number from %u to %u.\n", min, UINT_MAX);
        return false;
    }
    *out = (unsigned)n;
    return true;
}

void *appendItem(void *array, size_t count, size_t itemSize, const void *item)
{
    char *larger;
    if (itemSize == 0 || count >= SIZE_MAX / itemSize) return NULL;
    larger = realloc(array, (count + 1) * itemSize);
    if (larger) memcpy(larger + count * itemSize, item, itemSize);
    return larger;
}

void freeState(State *s)
{
    free(s->camps);
    free(s->families);
    free(s->volunteers);
    free(s->resources);
    free(s->records);
    free(s->transactions);
    *s = (State){0};
}

const Camp *findCamp(const State *s, int id)
{
    for (size_t i = 0; i < s->campCount; ++i)
        if (s->camps[i].campId == id) return &s->camps[i];
    return NULL;
}

const Family *findFamily(const State *s, int id)
{
    for (size_t i = 0; i < s->familyCount; ++i)
        if (s->families[i].familyId == id) return &s->families[i];
    return NULL;
}

Resource *findResource(State *s, int code)
{
    for (size_t i = 0; i < s->resourceCount; ++i)
        if (s->resources[i].resourceCode == code) return &s->resources[i];
    return NULL;
}

void refreshFamilyCounts(State *s)
{
    for (size_t i = 0; i < s->campCount; ++i) {
        s->camps[i].familyCount = 0;
        for (size_t j = 0; j < s->familyCount; ++j)
            if (s->families[j].campId == s->camps[i].campId)
                ++s->camps[i].familyCount;
    }
}

static bool goodText(const char *s, size_t capacity)
{
    if (!s[0] || !memchr(s, '\0', capacity)) return false;
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p)
        if (*p < 32 || *p == 127 || *p == '|') return false;
    return true;
}

/* Validate IDs, relationships and the distribution ledger before accepting a load. */
bool validState(const State *s)
{
    for (size_t i = 0; i < s->campCount; ++i) {
        const Camp *c = &s->camps[i];
        if (c->campId <= 0 || findCamp(s,c->campId) != c ||
            !goodText(c->campName,sizeof c->campName) ||
            !goodText(c->location,sizeof c->location) ||
            !goodText(c->contact,sizeof c->contact)) return false;
    }

    for (size_t i = 0; i < s->familyCount; ++i) {
        const Family *f = &s->families[i];
        if (f->familyId <= 0 || findFamily(s,f->familyId) != f ||
            !findCamp(s,f->campId) || !goodText(f->familyName,sizeof f->familyName))
            return false;
    }

    for (size_t i = 0; i < s->volunteerCount; ++i) {
        const Volunteer *v = &s->volunteers[i];
        if (v->volunteerId <= 0 || !findCamp(s,v->campId) ||
            !goodText(v->volunteerName,sizeof v->volunteerName) ||
            !goodText(v->contact,sizeof v->contact)) return false;
        for (size_t j = 0; j < i; ++j)
            if (s->volunteers[j].volunteerId == v->volunteerId) return false;
    }

    for (size_t i = 0; i < s->resourceCount; ++i) {
        const Resource *r = &s->resources[i];
        if (r->resourceCode <= 0 || r->category < CAT_FOOD || r->category > CAT_OTHER ||
            !goodText(r->resourceName,sizeof r->resourceName) ||
            !goodText(r->unit,sizeof r->unit)) return false;
        for (size_t j = 0; j < i; ++j)
            if (s->resources[j].resourceCode == r->resourceCode) return false;
    }

    size_t matchedTransactions = 0;
    for (size_t i = 0; i < s->recordCount; ++i) {
        const Distribution *d = &s->records[i];
        const Family *f = findFamily(s,d->familyId);
        bool hasResource = false;
        if (d->requirementId <= 0 || !f || f->campId != d->campId ||
            d->requestedQuantity == 0 || d->distributedQuantity > d->requestedQuantity)
            return false;
        for (size_t j = 0; j < i; ++j)
            if (s->records[j].requirementId == d->requirementId) return false;
        for (size_t j = 0; j < s->resourceCount; ++j)
            if (s->resources[j].resourceCode == d->resourceCode) hasResource = true;
        if (!hasResource) return false;
        unsigned total = 0;
        for (size_t j = 0; j < s->transactionCount; ++j) {
            const Transaction *t = &s->transactions[j];
            if (t->requirementId != d->requirementId) continue;
            if (t->campId != d->campId || t->familyId != d->familyId ||
                t->resourceCode != d->resourceCode || !t->quantity ||
                t->quantity > d->distributedQuantity - total) return false;
            total += t->quantity;
            ++matchedTransactions;
        }
        if (total != d->distributedQuantity) return false;
    }
    return matchedTransactions == s->transactionCount;
}

static void addVolunteer(State *s)
{
    Volunteer v = {0};
    if (!s->campCount) { puts("Register a camp first."); return; }
    if (!readInt("Volunteer ID: ",1,INT_MAX,&v.volunteerId)) return;
    for (size_t i = 0; i < s->volunteerCount; ++i) {
        if (s->volunteers[i].volunteerId == v.volunteerId) {
            puts("Volunteer ID already exists.");
            return;
        }
    }
    if (!readInt("Camp ID: ",1,INT_MAX,&v.campId)) return;
    if (!findCamp(s,v.campId)) { puts("Camp not found."); return; }
    if (!readLine("Volunteer name: ",v.volunteerName,sizeof v.volunteerName) ||
        !readLine("Contact: ",v.contact,sizeof v.contact)) return;
    Volunteer *grown = appendItem(s->volunteers,s->volunteerCount,sizeof v,&v);
    if (!grown) { puts("Could not allocate memory."); return; }
    s->volunteers = grown;
    ++s->volunteerCount;
    puts("Volunteer registered.");
}

static void manageCamps(State *s)
{
    int choice;
    puts("1. Add camp\n2. Register affected family");
    if (!readInt("Choose: ",1,2,&choice)) return;
    if (choice == 1) addCamp(s);
    else addFamily(s);
}

static void manageFiles(State *s)
{
    int choice, confirm;
    puts("1. Save records and export report\n2. Load saved records");
    if (!readInt("Choose: ",1,2,&choice)) return;
    if (choice == 1) {
        if (saveRecords(s)) {
            puts("Records saved.");
            exportReliefReport(s);
        }
    } else if (readInt("Load replaces unsaved changes. Continue? (1 yes, 0 no): ",
                       0,1,&confirm) && confirm) {
        if (loadRecords(s)) puts("Records loaded.");
    }
}

int main(void)
{
    State s = {0};
    int choice;
    if (!loadRecords(&s)) {
        fputs("Stopped to avoid overwriting unreadable saved files.\n",stderr);
        freeState(&s);
        return EXIT_FAILURE;
    }
    for (;;) {
        puts("\nDISASTER RELIEF RESOURCE DISTRIBUTION SYSTEM"
             "\n1. Add camp / register affected family"
             "\n2. Add resource / update stock"
             "\n3. Register requirement"
             "\n4. Distribute resource"
             "\n5. Display stock"
             "\n6. Display pending requirements"
             "\n7. Display camp report"
             "\n8. Add volunteer details"
             "\n9. Display dashboard"
             "\n10. Save and load records"
             "\n11. Exit");
        if (!readInt("Choose: ",1,11,&choice)) {
            if (feof(stdin) || ferror(stdin)) break;
            continue;
        }
        switch (choice) {
            case 1: manageCamps(&s); break;
            case 2: addOrUpdateResource(&s); break;
            case 3: recordRequirement(&s); break;
            case 4: distributeRequirement(&s); break;
            case 5: displayStock(&s); break;
            case 6: displayPendingRequirements(&s); break;
            case 7: generateCampReport(&s); break;
            case 8: addVolunteer(&s); break;
            case 9: displayReliefDashboard(&s); break;
            case 10: manageFiles(&s); break;
            case 11:
                if (!saveRecords(&s)) {
                    puts("Save failed. Still in menu; fix the file error and retry.");
                    break;
                }
                freeState(&s);
                puts("Records saved. Goodbye.");
                return EXIT_SUCCESS;
        }
    }
    /* Do not save a partially entered session if the input stream closes. */
    freeState(&s);
    return EXIT_SUCCESS;
}
