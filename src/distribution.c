#include "relief.h"

#include <stdio.h>

static size_t distributionCounter;

void recordRequirement(State *s)
{
    Distribution item = {0};
    const Family *family;
    int highestId = 0;
    if (!s->familyCount || !s->resourceCount) {
        puts("Register a family and a resource before recording needs.");
        return;
    }
    if (!readInt("Family ID: ",1,INT_MAX,&item.familyId)) return;
    family = findFamily(s,item.familyId);
    if (!family) { puts("Family not found."); return; }
    item.campId = family->campId;
    if (!readInt("Resource code: ",1,INT_MAX,&item.resourceCode)) return;
    if (!findResource(s,item.resourceCode)) { puts("Resource not found."); return; }
    if (!readUInt("Required quantity: ",1,&item.requestedQuantity)) return;

    for (size_t i = 0; i < s->recordCount; ++i)
        if (s->records[i].requirementId > highestId) highestId = s->records[i].requirementId;
    if (highestId == INT_MAX) { puts("No more requirement IDs are available."); return; }
    item.requirementId = highestId + 1;
    Distribution *grown = appendItem(s->records,s->recordCount,sizeof item,&item);
    if (!grown) { puts("Could not allocate memory."); return; }
    s->records = grown;
    ++s->recordCount;
    printf("Requirement #%d recorded for camp %d.\n",item.requirementId,item.campId);
}

/* Exposed helper from the outline: return 1 if stock was deducted. */
int distributeResource(Resource *resource, int quantity)
{
    if (!resource || quantity <= 0 || (unsigned)quantity > resource->availableQuantity)
        return 0;
    resource->availableQuantity -= (unsigned)quantity;
    return 1;
}

void distributeRequirement(State *s)
{
    int id, quantity;
    Distribution *record = NULL;
    Resource *resource;
    if (!s->recordCount) { puts("No requirements recorded."); return; }
    if (!readInt("Requirement ID: ",1,INT_MAX,&id)) return;
    for (size_t i = 0; i < s->recordCount; ++i)
        if (s->records[i].requirementId == id) { record = &s->records[i]; break; }
    if (!record) { puts("Requirement not found."); return; }
    const Family *family = findFamily(s,record->familyId);
    resource = findResource(s,record->resourceCode);
    if (!resource || !findCamp(s,record->campId) || !family ||
        family->campId != record->campId) {
        puts("Requirement has an invalid resource, camp, or family.");
        return;
    }
    unsigned pending = record->requestedQuantity - record->distributedQuantity;
    if (!pending) { puts("This requirement is already fulfilled."); return; }
    printf("Pending: %u %s. In stock: %u %s.\n",
           pending,resource->unit,resource->availableQuantity,resource->unit);
    if (!readInt("Quantity to distribute: ",1,INT_MAX,&quantity)) return;
    if ((unsigned)quantity > pending) { puts("Exceeds pending requirement."); return; }
    if ((unsigned)quantity > resource->availableQuantity) {
        puts("Insufficient stock. No distribution recorded.");
        return;
    }

    /* Reserve ledger space first, so allocation failure cannot change stock. */
    Transaction entry = {record->requirementId,record->campId,record->familyId,
                         record->resourceCode,(unsigned)quantity};
    Transaction *grown = appendItem(s->transactions,s->transactionCount,
                                    sizeof entry,&entry);
    if (!grown) { puts("Could not allocate memory."); return; }
    s->transactions = grown;
    if (!distributeResource(resource,quantity)) return;
    record->distributedQuantity += (unsigned)quantity;

    /* Rebase the static sequence on the loaded ledger before each new entry. */
    distributionCounter = s->transactionCount;
    s->transactionCount = ++distributionCounter;
    printf("Distribution #%zu recorded. Pending: %u %s.\n",
           distributionCounter,record->requestedQuantity-record->distributedQuantity,
           resource->unit);
}
