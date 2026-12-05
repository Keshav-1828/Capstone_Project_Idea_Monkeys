#include "relief.h"

#include <limits.h>
#include <stdio.h>

static const Resource *lookupResource(const State *s, int code)
{
    size_t i;

    for (i = 0; i < s->resourceCount; ++i)
        if (s->resources[i].resourceCode == code)
            return &s->resources[i];
    return NULL;
}

static unsigned outstanding(const Distribution *r)
{
    if (r->distributedQuantity >= r->requestedQuantity)
        return 0;
    return r->requestedQuantity - r->distributedQuantity;
}

static void printRequirement(FILE *out, const State *s, const Distribution *r)
{
    const Family *f = findFamily(s, r->familyId);
    const Resource *resource = lookupResource(s, r->resourceCode);
    const char *unit = resource != NULL ? resource->unit : "units";

    fprintf(out,
            "  Requirement %d | Family %d (%s) | Resource %d (%s)\n"
            "    Requested: %u %s | Delivered: %u %s | Pending: %u %s\n",
            r->requirementId, r->familyId, f != NULL ? f->familyName : "Unknown",
            r->resourceCode, resource != NULL ? resource->resourceName : "Unknown",
            r->requestedQuantity, unit, r->distributedQuantity, unit,
            outstanding(r), unit);
}

void displayPendingRequirements(const State *s)
{
    size_t i;
    bool any = false;

    puts("\nPending requirements");
    for (i = 0; i < s->recordCount; ++i) {
        const Distribution *r = &s->records[i];
        const Camp *c;

        if (outstanding(r) == 0)
            continue;
        any = true;
        c = findCamp(s, r->campId);
        printf("Camp %d (%s)\n", r->campId, c != NULL ? c->campName : "Unknown");
        printRequirement(stdout, s, r);
    }
    if (!any)
        puts("No pending requirements.");
}

void generateCampReport(const State *s)
{
    const Camp *c;
    FILE *out;
    size_t i, total = 0, open = 0;
    int id, closeResult;
    bool writeFailed;

    if (s->campCount == 0) {
        puts("No camps registered.");
        return;
    }
    if (!readInt("Camp ID for report: ", 1, INT_MAX, &id))
        return;
    c = findCamp(s, id);
    if (c == NULL) {
        puts("Camp not found.");
        return;
    }

    for (i = 0; i < s->recordCount; ++i) {
        const Distribution *r = &s->records[i];
        if (r->campId != id)
            continue;
        ++total;
        if (outstanding(r) != 0)
            ++open;
    }

    out = fopen("relief_report.txt", "w");
    if (out == NULL) {
        perror("Could not open relief_report.txt");
        return;
    }

    fprintf(out, "DISASTER RELIEF CAMP REPORT\n\n");
    fprintf(out, "Camp ID: %d\nCamp name: %s\nLocation: %s\nContact: %s\n",
            c->campId, c->campName, c->location, c->contact);
    fprintf(out, "Families registered: %zu\nRequirements: %zu\n"
                 "Open: %zu\nFulfilled: %zu\n\n",
            c->familyCount, total, open, total - open);
    fprintf(out, "Requirements by family\n");
    if (c->familyCount == 0)
        fprintf(out, "No registered families.\n");
    for (i = 0; i < s->familyCount; ++i) {
        const Family *f = &s->families[i];
        size_t j;
        bool any = false;
        if (f->campId != id)
            continue;
        fprintf(out, "\nFamily %d: %s\n", f->familyId, f->familyName);
        for (j = 0; j < s->recordCount; ++j) {
            const Distribution *r = &s->records[j];
            if (r->campId == id && r->familyId == f->familyId) {
                printRequirement(out, s, r);
                any = true;
            }
        }
        if (!any)
            fprintf(out, "  No requirements recorded.\n");
    }

    writeFailed = ferror(out) != 0;
    closeResult = fclose(out);
    if (writeFailed || closeResult != 0)
        puts("Could not finish writing relief_report.txt. The report may be incomplete.");
    else
        puts("Camp report written to relief_report.txt.");
}

/* Option 10 also exports a summary, as in the original single-file program. */
void exportReliefReport(const State *s)
{
    FILE *out = fopen("relief_report.txt", "w");
    if (!out) { perror("Could not open relief_report.txt"); return; }

    fprintf(out, "DISASTER RELIEF SUMMARY\nCamps: %zu | Families: %zu | Volunteers: %zu | Distribution transactions: %zu\n",
            s->campCount, s->familyCount, s->volunteerCount, s->transactionCount);
    fprintf(out, "\nAvailable stock\n");
    for (size_t i = 0; i < s->resourceCount; ++i) {
        const Resource *r = &s->resources[i];
        fprintf(out, "%d | %s | %u %s\n", r->resourceCode, r->resourceName,
                r->availableQuantity, r->unit);
    }
    fprintf(out, "\nRequirements by camp\n");
    for (size_t i = 0; i < s->campCount; ++i) {
        const Camp *camp = &s->camps[i];
        fprintf(out, "\nCamp %d (%s) | Families: %zu\n",
                camp->campId, camp->campName, camp->familyCount);
        for (size_t j = 0; j < s->recordCount; ++j)
            if (s->records[j].campId == camp->campId)
                printRequirement(out, s, &s->records[j]);
    }

    bool writeFailed = ferror(out) != 0;
    if (fclose(out) != 0 || writeFailed)
        puts("Records were saved, but the report may be incomplete.");
    else
        puts("Summary written to relief_report.txt.");
}
