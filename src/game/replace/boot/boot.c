/* The boot program's start-up on a 64-bit host.

   Why: three places keep an address in 32 bits, which is all of it on the
   console and on a 32-bit host, the low bits of it on a 64-bit one:
   - the word at 0x80016800, which points to the programs' EXEC records in
     the file table filetab_read fills (sys_init_files);
   - boot_data_file, a pointer variable into which the CD queue writes the
     address the file it names was loaded to as a word; its header's
     offsets are then added to the address as an int, and the sound bank's
     kept in an int, boot_spu_data (boot_load_step);
   - a TIM pack's offsets, added to the pack's address as a u32
     (sys_load_tim_pack).
   Here each address is found from its 32 bits (alphaville_ptr32, memory.h)
   or kept whole. On a 32-bit host they are Bellissima's.

   In a development build, boot_frame also passes the screens on the way
   to a mission or the title's menu (--mission, --title,
   src/game/develop.h). */
REPLACES(sys_init_files)
REPLACES(boot_load_step)
REPLACES(sys_load_tim_pack)
REPLACES(boot_frame)

#ifdef ALPHAVILLE_DEVELOPMENT
#include "develop.h"
#endif

extern int save_boot_load(void);

/* Bellissima's, which shows the Namco logo and the title's second screen
   while the data load: states 0 to 8 of boot_state, some five seconds. On
   the way to a mission or the title's menu, a development build goes from
   the first frame to what follows them (13), having done what they do
   besides showing: state 3's card check (save_boot_load) and the start of
   the loading. */
void boot_frame(void) {
#ifdef ALPHAVILLE_DEVELOPMENT
    if ((alphaville_develop_mission || alphaville_develop_title) && boot_state < 13) {
        if (boot_loading == 0) {
            save_boot_load();
            boot_loading = 1;
        }
        boot_state = 13;
    }
#endif
    BELLISSIMA(boot_frame)();
}

void sys_init_files(void) {
    unsigned int i;
    int *p = (int *)FIXED_RAM(0x80010000);

    for (i = 0; i < 0x2000; i++)
        *p++ = 0;
    save_init(1);
    /* boot.c declares filetab_read int; it returns int *. */
    *(int *)FIXED_RAM(0x80016800) = (int)(intptr_t)
        ((int *(*)(void *, char *, char *, char *))filetab_read)(
            (void *)FIXED_RAM(0x80016804), "\\ACE2.DAT;1", "\\ACE2.STH;1", "\\ACE2.STP;1");
    cdld_init();
    sys_exec = (struct EXEC *)alphaville_ptr32(*(unsigned int *)FIXED_RAM(0x80016800));
    boot_init_prims();
}

/* The sound bank's address, which Bellissima keeps in boot_spu_data. */
static unsigned char *boot_spu_bank;

int boot_load_step(void) {
    int st = boot_load_state;
    u32 *file;

    switch (st) {
    case 0:
        if (cdq_read_exec_header(0, sys_exec)) {
            boot_load_state = 1;
            break;
        }
        break;
    case 1:
        if (cdq_read_exec_header(1, sys_exec + 1)) {
            boot_load_state = 2;
            break;
        }
        break;
    case 2:
        cdq_set_load_area((intptr_t)FIXED_RAM(0x800C0000), 0, 0x100000, 0);
        sys_load_done = 0;
        if (!cdq_load_list(&boot_data_file, 1, sys_load_done_cb)) {
            printf("FAIL VAB READREQ\n");
            boot_load_state = 10;
            break;
        }
        boot_load_state = 3;
        break;
    case 3:
        if (sys_load_done != 0) {
            /* The queue wrote the file's address as a word over the
               file's id, which the variable's first word held. */
            file = (u32 *)alphaville_ptr32(*(unsigned int *)&boot_data_file);
            boot_data_file = file;
            boot_hdr_cursor = file + 5;
            boot_spu_bank = (unsigned char *)file + file[2];
            boot_spu_data = (int)(intptr_t)boot_spu_bank;
            boot_tim_pack0 = (u32 *)((char *)file + file[3]);
            boot_tim_pack1 = (u32 *)((char *)file + file[4]);
            boot_load_state = 4;
        }
        break;
    case 4:
        sys_load_done = 0;
        SpuSetTransferCallback(sys_load_done_cb);
        SpuSetTransferStartAddr(0x1010);
        SpuWrite(boot_spu_bank, 0x7EFF0);
        boot_load_state = 5;
        break;
    case 5:
        if (sys_load_done == 0)
            break;
        SpuSetTransferCallback(0);
        boot_load_state = 6;
        break;
    case 6:
        sys_load_done = 0;
        if (!cdq_load_entry(0, sys_exec, sys_load_done_cb)) {
            printf("FAIL REQCOMP\n");
            boot_load_state = 10;
            break;
        }
        boot_load_state = 7;
        break;
    case 7:
        if (sys_load_done == 0)
            break;
        boot_load_state = 8;
        break;
    case 8:
        sys_load_done = 0;
        if (!cdq_load_entry(1, sys_exec + 1, sys_load_done_cb)) {
            printf("FAIL REQCOMP\n");
            boot_load_state = 10;
            break;
        }
        boot_load_state = 9;
        break;
    case 9:
        if (sys_load_done == 0)
            break;
        boot_load_state = 10;
        break;
    case 10:
        return 1;
    }
    return 0;
}

void sys_load_tim_pack(u32 *pack) {
    int count;
    int i;
    u32 *offset;

    offset = pack + 1;
    count = *pack;
    for (i = 0; i < count; i++, offset++)
        sys_load_tim((int *)((char *)pack + *offset));
}
