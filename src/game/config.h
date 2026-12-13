/* The game's settings (docs/settings.md): its rows of the settings' table,
   registered with the platform (src/platform/settings.h), and the values
   their apply functions set for the game's code to read. The platform's own
   rows (edges, dither, sprites, resample, trace) are placed among them, so
   that the menu lists them as it always has. */
#ifndef ALPHAVILLE_CONFIG_H
#define ALPHAVILLE_CONFIG_H

#ifdef __cplusplus
extern "C" {
#endif

/* Registers the rows: before the settings are applied. */
void alphaville_config_register(void);

/* PsyCross's own textures' filter, which they share: the movies' (movie)
   or the player's model's texture's (config.c). */
void alphaville_custom_filter(int movie);

/* What the settings set, for the game's code (config.c says each). */
extern int alphaville_model_replay;
extern int alphaville_model_remastered;
extern int alphaville_framerate_display;
extern int alphaville_logic_display;
extern int alphaville_vertices_native;
extern int alphaville_vertices_between;
extern int alphaville_far_smooth;
extern int alphaville_depth_on;
extern int alphaville_shading_pixel;
extern int alphaville_distance_scale;

#ifdef __cplusplus
}
#endif

#endif /* ALPHAVILLE_CONFIG_H */
