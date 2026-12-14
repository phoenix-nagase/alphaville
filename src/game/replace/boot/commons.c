/* The buffer the boot program unpacks its title images into (boot.c),
   80 KB, one for every release: the port compiles every release's boot
   program, but plays one (dat00/commons.c says why it matters). */
SHARES(boot_image_buf)
