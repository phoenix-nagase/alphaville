/* The CD queue: files are read from the image at once instead of through
   the drive (../cd_queue.inc says why and how). */
REPLACES(cdq_update)

#include "../cd_queue.inc"
