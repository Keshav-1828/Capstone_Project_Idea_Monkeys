#include "relief.h"

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum FileKind { CAMPS, FAMILIES, VOLUNTEERS, RESOURCES, DISTRIBUTIONS, TRANSACTIONS, FILE_COUNT };
struct FilePaths { const char *name, *temp, *backup; };
#define PATHS(s) { s, s ".tmp", s ".bak" }
static const struct FilePaths files[FILE_COUNT] = {
    PATHS("camps.txt"), PATHS("families.txt"), PATHS("volunteers.txt"),
    PATHS("resources.txt"), PATHS("distribution.txt"), PATHS("transactions.txt")
};
#undef PATHS
static const char lockPath[] = ".relief-save.lock";

static void ioError(const char *verb, const char *path)
{
    int reason = errno;
    fprintf(stderr, "%s %s: %s\n", verb, path, strerror(reason));
}

/* Return 1 for existing, 0 for missing, -1 for an I/O error. */
static int exists(const char *path)
{
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        if (errno == ENOENT) return 0;
        ioError("Cannot open", path);
        return -1;
    }
    /* On platforms where fopen accepts a directory, reject it before rename. */
    (void)fgetc(file);
    bool readable = !ferror(file);
    if (!readable) ioError("Cannot read", path);
    if (fclose(file) != 0) {
        ioError("Cannot close", path);
        return -1;
    }
    return readable ? 1 : -1;
}

static bool lockFiles(void)
{
    FILE *lock = fopen(lockPath, "wx");
    if (lock == NULL) {
        if (errno == EEXIST) {
            fprintf(stderr, "%s exists: another operation or interrupted save. "
                    "Check the data and any .bak files before removing it.\n", lockPath);
        } else {
            ioError("Cannot create", lockPath);
        }
        return false;
    }
    if (fclose(lock) != 0) {
        ioError("Cannot close", lockPath);
        if (remove(lockPath) != 0) ioError("Cannot remove", lockPath);
        return false;
    }
    return true;
}

static bool unlockFiles(void)
{
    if (remove(lockPath) == 0) return true;
    ioError("Cannot remove", lockPath);
    return false;
}

static int countExisting(void)
{
    int count = 0;
    for (size_t i = 0; i < FILE_COUNT; ++i) {
        int state = exists(files[i].name);
        if (state < 0) return -1;
        count += state;
    }
    if (count != 0 && count != FILE_COUNT) {
        fprintf(stderr, "Incomplete relief data: expected all %d files or none.\n", FILE_COUNT);
        return -1;
    }
    return count;
}

/* Fields are tab-separated; backslash, tab and line breaks are escaped. */
static bool writeText(FILE *file, const char *text, size_t capacity)
{
    const char *end = memchr(text, '\0', capacity);
    if (end == NULL) return false;
    for (; text != end; ++text) {
        int c = (unsigned char)*text;
        if (c == '\\' || c == '\t' || c == '\n' || c == '\r') {
            if (fputc('\\', file) == EOF) return false;
            if (c != '\\') c = c == '\t' ? 't' : c == '\n' ? 'n' : 'r';
        }
        if (fputc(c, file) == EOF) return false;
    }
    return true;
}

static bool writeRecord(FILE *file, enum FileKind kind, const State *s, size_t i)
{
#define TEXT(field) writeText(file, (field), sizeof (field))
#define VALID(call) ((call) >= 0)
    switch (kind) {
    case CAMPS: {
        const Camp *r = &s->camps[i];
        return VALID(fprintf(file, "%d\t", r->campId)) && TEXT(r->campName) &&
               VALID(fputc('\t', file)) && TEXT(r->location) &&
               VALID(fputc('\t', file)) && TEXT(r->contact) && VALID(fputc('\n', file));
    }
    case FAMILIES: {
        const Family *r = &s->families[i];
        return VALID(fprintf(file, "%d\t%d\t", r->familyId, r->campId)) &&
               TEXT(r->familyName) && VALID(fputc('\n', file));
    }
    case VOLUNTEERS: {
        const Volunteer *r = &s->volunteers[i];
        return VALID(fprintf(file, "%d\t%d\t", r->volunteerId, r->campId)) &&
               TEXT(r->volunteerName) && VALID(fputc('\t', file)) &&
               TEXT(r->contact) && VALID(fputc('\n', file));
    }
    case RESOURCES: {
        const Resource *r = &s->resources[i];
        return VALID(fprintf(file, "%d\t", r->resourceCode)) && TEXT(r->resourceName) &&
               VALID(fputc('\t', file)) && TEXT(r->unit) &&
               VALID(fprintf(file, "\t%d\t%u\n", (int)r->category, r->availableQuantity));
    }
    case DISTRIBUTIONS: {
        const Distribution *r = &s->records[i];
        return VALID(fprintf(file, "%d\t%d\t%d\t%d\t%u\t%u\n", r->requirementId, r->campId,
                             r->familyId, r->resourceCode, r->requestedQuantity,
                             r->distributedQuantity));
    }
    case TRANSACTIONS: {
        const Transaction *r = &s->transactions[i];
        return VALID(fprintf(file, "%d\t%d\t%d\t%d\t%u\n", r->requirementId, r->campId,
                             r->familyId, r->resourceCode, r->quantity));
    }
    default: return false;
    }
#undef VALID
#undef TEXT
}

static size_t recordCount(enum FileKind kind, const State *s)
{
    const size_t counts[FILE_COUNT] = {
        s->campCount, s->familyCount, s->volunteerCount,
        s->resourceCount, s->recordCount, s->transactionCount
    };
    return counts[kind];
}

static bool stageFile(enum FileKind kind, const State *s, bool *created)
{
    const char *path = files[kind].temp;
    FILE *file = fopen(path, "wx");
    if (file == NULL) {
        ioError("Cannot create", path);
        return false;
    }
    *created = true;
    size_t count = recordCount(kind, s);
    bool ok = fprintf(file, "RELIEF1\t%zu\n", count) >= 0;
    for (size_t i = 0; ok && i < count; ++i) ok = writeRecord(file, kind, s, i);
    if (fclose(file) != 0) {
        ioError("Cannot flush/close", path);
        return false;
    }
    if (!ok) fprintf(stderr, "Could not write all records to %s.\n", path);
    return ok;
}

bool saveRecords(const State *s)
{
    if (s == NULL || !validState(s)) {
        fprintf(stderr, "Cannot save invalid relief records.\n");
        return false;
    }
    if (!lockFiles()) return false;

    bool temporary[FILE_COUNT] = {false}, backedUp[FILE_COUNT] = {false};
    bool installed[FILE_COUNT] = {false};
    int previous = countExisting();
    bool ok = previous >= 0;
    for (size_t i = 0; ok && i < FILE_COUNT; ++i) {
        int backup = exists(files[i].backup);
        if (backup != 0) {
            if (backup > 0)
                fprintf(stderr, "%s already exists; move the recovery copy aside before saving.\n",
                        files[i].backup);
            ok = false;
        }
    }
    for (size_t i = 0; ok && i < FILE_COUNT; ++i)
        ok = stageFile((enum FileKind)i, s, &temporary[i]);

    /* Back up the old complete set before replacing any records. */
    for (size_t i = 0; ok && previous > 0 && i < FILE_COUNT; ++i) {
        if (rename(files[i].name, files[i].backup) == 0) backedUp[i] = true;
        else {
            ioError("Cannot back up", files[i].name);
            ok = false;
        }
    }
    for (size_t i = 0; ok && i < FILE_COUNT; ++i) {
        if (rename(files[i].temp, files[i].name) == 0) {
            temporary[i] = false;
            installed[i] = true;
        } else {
            ioError("Cannot install", files[i].name);
            ok = false;
        }
    }

    bool restored = true;
    if (!ok) {
        for (size_t i = 0; i < FILE_COUNT; ++i) {
            if (installed[i] && remove(files[i].name) != 0) {
                ioError("Cannot undo the new file", files[i].name);
                restored = false;
            }
        }
        for (size_t i = 0; i < FILE_COUNT; ++i) {
            if (backedUp[i] && rename(files[i].backup, files[i].name) != 0) {
                ioError("Cannot restore", files[i].backup);
                restored = false;
            }
        }
    }
    for (size_t i = 0; i < FILE_COUNT; ++i) {
        if (temporary[i] && remove(files[i].temp) != 0) ioError("Cannot remove", files[i].temp);
        if (ok && backedUp[i] && remove(files[i].backup) != 0) ioError("Cannot remove", files[i].backup);
    }
    if (!restored) {
        fprintf(stderr, "Recovery required: the save lock and remaining backups were kept.\n");
        return false;
    }
    return unlockFiles() && ok;
}

/* 1 = complete line, 0 = EOF, -1 = too long, truncated, invalid or I/O error. */
static int readDataLine(FILE *file, char *line, size_t capacity)
{
    size_t length = 0;
    int c;
    while ((c = fgetc(file)) != EOF) {
        if (c == '\n') {
            if (length > 0 && line[length - 1] == '\r') --length;
            line[length] = '\0';
            return 1;
        }
        if (c == '\0' || length + 1 >= capacity) return -1;
        line[length++] = (char)c;
    }
    return length == 0 && !ferror(file) ? 0 : -1;
}

static bool splitFields(char *line, char **fields, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        fields[i] = line;
        char *tab = strchr(line, '\t');
        if (i + 1 == count) return tab == NULL;
        if (tab == NULL) return false;
        *tab = '\0';
        line = tab + 1;
    }
    return false;
}

static bool readNumber(const char *text, uintmax_t limit, uintmax_t *out)
{
    if (*text == '\0') return false;
    uintmax_t value = 0;
    for (; *text != '\0'; ++text) {
        if (*text < '0' || *text > '9') return false;
        unsigned digit = (unsigned)(*text - '0');
        if (value > limit / 10 || (value == limit / 10 && digit > limit % 10)) return false;
        value = value * 10 + digit;
    }
    *out = value;
    return true;
}

static bool readDataInt(const char *text, int *out)
{
    uintmax_t value;
    if (!readNumber(text, INT_MAX, &value)) return false;
    *out = (int)value;
    return true;
}

static bool readDataUnsigned(const char *text, unsigned *out)
{
    uintmax_t value;
    if (!readNumber(text, UINT_MAX, &value)) return false;
    *out = (unsigned)value;
    return true;
}

static bool readText(const char *field, char *out, size_t capacity)
{
    size_t n = 0;
    while (*field != '\0') {
        char c = *field++;
        if (c == '\\') {
            switch (*field) {
            case '\\': c = '\\'; break;
            case 't': c = '\t'; break;
            case 'n': c = '\n'; break;
            case 'r': c = '\r'; break;
            default: return false;
            }
            ++field;
        }
        if (n + 1 >= capacity) return false;
        out[n++] = c;
    }
    out[n] = '\0';
    return true;
}

static bool parseRecord(char *line, enum FileKind kind, State *s)
{
    char *f[6];
#define INT(i, field) readDataInt(f[i], &r.field)
#define UNS(i, field) readDataUnsigned(f[i], &r.field)
#define TEXT(i, field) readText(f[i], r.field, sizeof r.field)
#define APPEND(array, count) do { \
        void *grown = appendItem(s->array, s->count, sizeof r, &r); \
        if (grown == NULL) return false; \
        s->array = grown; \
        ++s->count; \
        return true; \
    } while (0)
    switch (kind) {
    case CAMPS: {
        Camp r = {0};
        if (!(splitFields(line, f, 4) && INT(0, campId) && TEXT(1, campName) &&
              TEXT(2, location) && TEXT(3, contact))) return false;
        APPEND(camps, campCount);
    }
    case FAMILIES: {
        Family r = {0};
        if (!(splitFields(line, f, 3) && INT(0, familyId) && INT(1, campId) &&
              TEXT(2, familyName))) return false;
        APPEND(families, familyCount);
    }
    case VOLUNTEERS: {
        Volunteer r = {0};
        if (!(splitFields(line, f, 4) && INT(0, volunteerId) && INT(1, campId) &&
              TEXT(2, volunteerName) && TEXT(3, contact))) return false;
        APPEND(volunteers, volunteerCount);
    }
    case RESOURCES: {
        Resource r = {0};
        int category;
        if (!splitFields(line, f, 5) || !INT(0, resourceCode) || !TEXT(1, resourceName) ||
            !TEXT(2, unit) || !readDataInt(f[3], &category) || category < (int)CAT_FOOD ||
            category > (int)CAT_OTHER || !UNS(4, availableQuantity)) return false;
        r.category = (Category)category;
        APPEND(resources, resourceCount);
    }
    case DISTRIBUTIONS: {
        Distribution r = {0};
        if (!(splitFields(line, f, 6) && INT(0, requirementId) && INT(1, campId) &&
              INT(2, familyId) && INT(3, resourceCode) && UNS(4, requestedQuantity) &&
              UNS(5, distributedQuantity))) return false;
        APPEND(records, recordCount);
    }
    case TRANSACTIONS: {
        Transaction r = {0};
        if (!(splitFields(line, f, 5) && INT(0, requirementId) && INT(1, campId) &&
              INT(2, familyId) && INT(3, resourceCode) && UNS(4, quantity))) return false;
        APPEND(transactions, transactionCount);
    }
    default: return false;
    }
#undef APPEND
#undef TEXT
#undef UNS
#undef INT
}

static bool loadFile(enum FileKind kind, State *s)
{
    const char *path = files[kind].name;
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        ioError("Cannot open", path);
        return false;
    }
    char line[1024], *header[2];
    uintmax_t count = 0;
    bool ok = readDataLine(file, line, sizeof line) == 1 && splitFields(line, header, 2) &&
              strcmp(header[0], "RELIEF1") == 0 && readNumber(header[1], SIZE_MAX, &count);
    uintmax_t number = 1;
    for (uintmax_t i = 0; ok && i < count; ++i) {
        if (number < UINTMAX_MAX) ++number;
        ok = readDataLine(file, line, sizeof line) == 1 && parseRecord(line, kind, s);
    }
    if (ok) {
        if (number < UINTMAX_MAX) ++number;
        ok = readDataLine(file, line, sizeof line) == 0;
    }
    if (!ok) fprintf(stderr, "%s line %" PRIuMAX ": malformed, incomplete or unreadable data.\n",
                     path, number);
    if (fclose(file) != 0) {
        ioError("Cannot close", path);
        ok = false;
    }
    return ok;
}

bool loadRecords(State *s)
{
    if (s == NULL || !lockFiles()) return false;
    State candidate = {0};
    int previous = countExisting();
    bool ok = previous >= 0;
    for (size_t i = 0; ok && previous > 0 && i < FILE_COUNT; ++i)
        ok = loadFile((enum FileKind)i, &candidate);
    if (ok && previous > 0) refreshFamilyCounts(&candidate);
    if (ok && previous > 0 && !validState(&candidate)) {
        fprintf(stderr, "Relief data is inconsistent: no records were loaded.\n");
        ok = false;
    }
    if (!unlockFiles()) ok = false;
    if (ok && previous > 0) {
        freeState(s);
        *s = candidate;
    } else {
        freeState(&candidate);
    }
    return ok;
}
