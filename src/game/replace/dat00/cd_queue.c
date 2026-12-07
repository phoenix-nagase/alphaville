/* The CD queue: files are read from the image at once instead of through
   the drive, and placed by host addresses (../cd_queue.inc says why and
   how). */
REPLACES(cdq_update)
REPLACES(cdq_load_list)

#include "../cd_queue.inc"
