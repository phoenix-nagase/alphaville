/* The player's log: Alphaville.log in the player's folder (prefs.h), which
   says what went wrong, for a report. PsyCross's messages go to it too
   (PsyX_Log_SetFile). On the web there is no file: the messages go to the
   browser's console. */
#ifndef ALPHAVILLE_LOG_H
#define ALPHAVILLE_LOG_H

#ifdef __cplusplus
extern "C" {
#endif

/* Opens the log, writes the version and the system at its top, and has a
   crash written to it (alphaville_log_crashes). Before anything else that
   can go wrong. */
void alphaville_log_open(void);

/* Has a crash written to the log, with where it was: the address and the
   stack. Once the log is open, and again after PsyX_Initialise, whose own
   handler on Windows would take the crash's place. Nothing is done until a
   crash. */
void alphaville_log_crashes(void);

/* A message on the standard error, "alphaville: " before it, and in the
   log at once. */
void alphaville_error(const char *format, ...)
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;

/* A line for the player's report: on the standard output as the port's
   other lines, "alphaville: " before it, in the log, and on Android in its
   own log (logcat) too. Seldom: what a player may be asked to send (a game
   controller's axes, the menu opened). */
void alphaville_log(const char *format, ...)
#if defined(__GNUC__) || defined(__clang__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;

#ifdef __cplusplus
}
#endif

#endif
