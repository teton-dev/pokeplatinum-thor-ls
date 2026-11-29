#include "vram_transfer.h"

#include <nitro.h>
#include <nnsys.h>
#include <string.h>

#include "constants/heap.h"

#include "heap.h"

#ifdef SDK_PORT
#include <stdio.h>
#endif

typedef struct VramTransferTaskManager {
    u32 max;
    u32 cur;
    NNSGfdVramTransferTask *tasks;
} VramTransferTaskManager;

static VramTransferTaskManager *sTransferTaskManager;

void VramTransfer_New(u32 capacity, enum HeapID heapID)
{
    GF_ASSERT(sTransferTaskManager == NULL);
    sTransferTaskManager = Heap_Alloc(heapID, sizeof(VramTransferTaskManager));
    GF_ASSERT(sTransferTaskManager);

    sTransferTaskManager->tasks = Heap_Alloc(heapID, sizeof(NNSGfdVramTransferTask) * capacity);
    sTransferTaskManager->max = capacity;
    sTransferTaskManager->cur = 0;

    NNS_GfdInitVramTransferManager(sTransferTaskManager->tasks, sTransferTaskManager->max);
}

void VramTransfer_Free(void)
{
    GF_ASSERT(sTransferTaskManager != NULL);

    Heap_Free(sTransferTaskManager->tasks);
    Heap_Free(sTransferTaskManager);

    sTransferTaskManager = NULL;
}

BOOL VramTransfer_Request(NNS_GFD_DST_TYPE type, u32 destAddr, void *buf, u32 size)
{
    GF_ASSERT(sTransferTaskManager);
#ifdef SDK_PORT
    // A texture or palette lookup that found nothing: the DS copies garbage from address 0, the port would crash
    if (buf == NULL) {
        printf("VRAM transfer with no source skipped (type %d, 0x%X bytes)\n", (int)type, (unsigned)size);
        return TRUE;
    }
#endif
    sTransferTaskManager->cur++;

    if (sTransferTaskManager->cur >= sTransferTaskManager->max) {
        GF_ASSERT(FALSE);
        return FALSE;
    }

    return NNS_GfdRegisterNewVramTransferTask(type, destAddr, buf, size);
}

void VramTransfer_Process(void)
{
    if (sTransferTaskManager) {
        NNS_GfdDoVramTransfer();
        sTransferTaskManager->cur = 0;
    }
}
