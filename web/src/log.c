/* Gens2.log: port of GOut2Log.pas.
 * Copyright 2004-2007 Dimitar Vangelovski, GPL v2.
 *
 * write2log(text, 0) starts a step ("Loading Textures...  "); the next
 * write2log(text, 1) ends it ("OK") and adds the time it took, as the
 * original did with GetTickCount. write_sum_time() writes the block total.
 * In the browser the file lives in the in-memory file system (/Gens2.log);
 * the page shows it from the ☰ menu. */
#include <stdio.h>
#include <time.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
#include "gens.h"

#ifndef GENS_LOG_FILE
#ifdef __EMSCRIPTEN__
#define GENS_LOG_FILE "/Gens2.log"
#else
#define GENS_LOG_FILE "Gens2.log"
#endif
#endif

static const char *const day_names[7] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
static const char *const month_names[12] = { "January", "February", "March", "April", "May", "June", "July",
                                             "August", "September", "October", "November", "December" };

static int created, cannot_create, old_newline = 1;
static double start_time, sum_time;

static double now_ms(void) {
#ifdef __EMSCRIPTEN__
    return emscripten_get_now();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
#endif
}

const char *log_file_path(void) { return GENS_LOG_FILE; }

void write2log(const char *note, int newline) {
    if (cannot_create) return;
    FILE *f = fopen(GENS_LOG_FILE, created ? "a" : "w");
    if (!f) { cannot_create = 1; return; }
    if (!created) {
        time_t t = time(NULL);
        struct tm *lt = localtime(&t);
        fprintf(f, "\n--------------------------------------------------------------------------\n");
        fprintf(f, "--- Gens II 3D Engine ver 1.0 beta 3 (c) 2004-2005 by Dime Vangelovski ---\n");
        fprintf(f, "--------------------------------------------------------------------------\n\n");
        fprintf(f, "--- This log file was automatically created by the Gens 2 3D Engine ---\n");
        fprintf(f, "--- (browser port: C compiled to WebAssembly, software rendering)  ---\n\n");
        fprintf(f, "Log file created : %s, %s %d, %d ; %d:%d:%d\n\n\n", day_names[lt->tm_wday], month_names[lt->tm_mon],
                lt->tm_mday, lt->tm_year + 1900, lt->tm_hour, lt->tm_min, lt->tm_sec);
        created = 1;
    }
    if (!note[0]) fputc('\n', f);
    else if (newline) {
        if (!old_newline) {
            double ms = now_ms() - start_time;
            fprintf(f, "%s --- %.0f ms.\n", note, ms);
            sum_time += ms;
        } else fprintf(f, "%s\n", note);
    } else {
        fputs(note, f);
        start_time = now_ms();
    }
    fclose(f);
    old_newline = newline;
}

void write_sum_time(void) {
    if (cannot_create || !created) return;
    FILE *f = fopen(GENS_LOG_FILE, "a");
    if (!f) return;
    fprintf(f, "Total time for this block is : %.0f ms.\n", sum_time);
    sum_time = 0;
    fclose(f);
}
