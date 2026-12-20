/* Private snapshot of an ordinary frame. Never count imported or borrowed storage. */
enum { MEM_SLOTS=SLOT_COUNT+OF_COUNT+FG_CURRENT+7, MEM_STEPS=64 };

struct mem_item {
    const char *group;
    char name[32];
    VkDeviceMemory memory;
    VkDeviceSize bytes;
    unsigned uses;
};

struct mem_step {
    const char *name;
    unsigned level;
    unsigned char used[MEM_SLOTS];
};

struct sp_memory {
    struct mem_item items[MEM_SLOTS];
    struct mem_step steps[MEM_STEPS];
    VkDeviceSize live,peak,imported;
    unsigned count,steps_used,active,failed;
};
