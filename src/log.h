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

#ifdef __cplusplus
}
#endif

#endif
