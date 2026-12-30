/*
 * Various installation dependent routines
 *
 * @(#)mach_dep.c       4.37 (Berkeley) 05/23/83
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE for full copyright and licensing information.
 */

/*
 * The various tuneable defines are:
 *
 *      LOCKPATH        Path of the lock file
 *      SCOREPATH       Path of the score file
 *      ALLSCORES       Score file is top ten scores, not top ten
 *                      players.  This is only useful only when a few
 *                      people will be playing; otherwise the score file
 *                      gets hogged by just a few people.
 *      NUMSCORES       Number of scores in the score file (default 10).
 *      MAXLOAD         What (if any) the maximum load average should be
 *                      when people are playing.  Since it is divided
 *                      by 10, to specify a load limit of 4.0, MAXLOAD
 *                      should be "40".  If defined, then
 *      CHECKTIME       How often/if it should check during the game
 *                      for high load average.
 */

#include <signal.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <limits.h>
#include <string.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <sys/file.h>

#include "modern_curses.h"
#include "have_strlcat.h"
#include "have_strlcpy.h"
#include "strl.h"
#include "extern.h"
#include "config.h"
#include "score.h"
#include "rogue.h"

#define NOOP(x) (x += 0)

#ifdef CHECKTIME
static int num_checks = 0; /* times we've gone over in checkout() */

#  define MAX_MSGS 3
// clang-format off
char *msgs[MAX_MSGS + PAD] = { /* +1 for paranoia */
    "The load is too high to be playing.  Please leave in %0.1f minutes",
    "Please save your game.  You have %0.1f minutes",
    "Last warning.  You have %0.1f minutes to leave",
    "You took too longer than %0.1f minutes", /* not printed */
    NULL /* paranoia */
};
// clang-format on

#endif /* CHECKTIME */

static int lock_fd = -1;    /* rogue lock file descriptor, <0 ==> rogue lock file not open */
static bool locked = false; /* true ==> locked, false ==> not locked */

/*
 * init_check:
 *      Check out too see if it is proper to play the game now
 */

void
init_check(void)
{
#if defined(MAXLOAD)
    if (too_much()) {
        printf("Sorry, %s, but the system is too loaded now.\n", whoami);
        printf("Try again later.  Meanwhile, why not enjoy a%s %s?\n", vowelstr(fruit), fruit);
        fflush(stdout);
        if (author()) {
            printf("However, since you're a good guy, it's up to you\n");
            fflush(stdout);
        } else {
            exit(30); /*coo*/
        }
    }
#endif
}

/*
 * open_score:
 *      Open up the score file for future use
 */

void
open_score(void)
{
    struct stat buf; /* score file status */
    numscores = NUMSCORES;

#ifdef ALLSCORES
    allscore = true;
#else  /* ALLSCORES */
    allscore = false;
#endif /* ALLSCORES */

    /*
     * We drop setgid privileges after opening the score file, so subsequent
     * open()'s will fail.  Just reuse the earlier file handle.
     */

    if (scoreboard != NULL) {
        rewind(scoreboard);
        return;
    }

    scoreboard = fopen(score_path, "r+");

    /*
     * If we opened a score file, verify that the score file size is correct
     *
     * If the score file as empty, close the score file and let the next section
     * initialize the score file.
     */
    if (scoreboard != NULL) {

        /*
         * determine size of the opened score file
         */
        if (fstat(fileno(scoreboard), &buf) < 0) {
            /* stat filed, close down and treat as if the previous open failed */
            fclose(scoreboard);
            scoreboard = NULL;

            /*
             * if score file is empty
             */
        } else if (buf.st_size == 0) {
            /* close score file, and let the next section initialize the score file */
            fclose(scoreboard);
            scoreboard = NULL;
        }
    }

    /*
     * initialize the score file if the score file is not open
     */
    if (scoreboard == NULL) {
        SCORE top_scores[NUMSCORES + PAD]; /* scores from the score file, +1 for paranoia */
#if defined(SIGHUP)
        void (*sig_hup)(int);
#endif
#if defined(SIGINT)
        void (*sig_int)(int);
#endif
#if defined(SIGQUIT)
        void (*sig_quit)(int);
#endif
#if defined(SIGTERM)
        void (*sig_term)(int);
#endif
        int i;

        /*
         * temporarily disable SIGHUP, SIGINT, SIGQUIT, and SIGTERM
         */
#if defined(SIGHUP)
        sig_hup = signal(SIGHUP, SIG_IGN);
#endif
#if defined(SIGINT)
        sig_int = signal(SIGINT, SIG_IGN);
#endif
#if defined(SIGQUIT)
        sig_quit = signal(SIGQUIT, SIG_IGN);
#endif
#if defined(SIGTERM)
        sig_term = signal(SIGTERM, SIG_IGN);
#endif

        /*
         * create and truncate a writable score file
         */
        scoreboard = fopen(score_path, "w+");
        if (scoreboard == NULL) {
            printf("Could not open %s for writing: %s\n", score_path, strerror(errno));
            fflush(stdout);
            exit(31);
        }
        md_chmod(score_path, 0664);

        /*
         * initialize all scores
         */
        memset(top_scores, 0, sizeof(top_scores)); /* paranoia */
        for (i = 0; i < NUMSCORES; ++i) {
            init_score_value(&top_scores[i]);
        }

        /*
         * write the score file with initialized scores, and then rewind it
         */
        wr_score(top_scores);

        /*
         * restore SIGHUP, SIGINT, SIGQUIT, and SIGTERM
         */
#if defined(SIGINT)
        signal(SIGINT, sig_hup);
#endif
#if defined(SIGINT)
        signal(SIGINT, sig_int);
#endif
#if defined(SIGQUIT)
        signal(SIGQUIT, sig_quit);
#endif
#if defined(SIGTERM)
        signal(SIGTERM, sig_term);
#endif
    }
}

/*
 * getltchars:
 *      Get the local tty chars for later use
 */

void
getltchars(void)
{
    got_ltc = true;
    orig_dsusp = md_dsuspchar();
    md_setdsuspchar(md_suspchar());
}

/*
 * setup:
 *      Setup signal handlers to auto_save(), and get the terminal setup.
 */

void
setup(void)
{
#ifdef DUMP
    md_onsignal_default();
#else
    md_onsignal_autosave(); /* most signals that can be caught will save the rogue game */
#endif

#ifdef CHECKTIME
    md_start_checkout_timer(CHECKTIME * 60);
    num_checks = 0;
#endif

    raw();    /* Raw mode */
    noecho(); /* Echo off */
    keypad(stdscr, 1);
    getltchars(); /* get the local tty chars */
}

/*
 * resetltchars:
 *      Reset the local tty chars to original values.
 */
void
resetltchars(void)
{
    if (got_ltc) {
        md_setdsuspchar(orig_dsusp);
    }
}

/*
 * playltchars:
 *      Set local tty chars to the values we use when playing.
 */
void
playltchars(void)
{
    if (got_ltc) {
        md_setdsuspchar(md_suspchar());
    }
}

/*
 * start_score:
 *      Start the scoring sequence
 */

void
start_score(void)
{
#ifdef CHECKTIME
    md_stop_checkout_timer();
#endif
}

#if defined(MAXLOAD)
/*
 * too_much:
 *      See if the system is being used too much for this game
 */
int
too_much(void)
{
#  ifdef MAXLOAD
    double avec[3];
#  else
    int cnt;
#  endif

#  ifdef MAXLOAD
    md_loadav(avec);
    if (avec[1] > (MAXLOAD / 10.0)) {
        return true;
    }
#  endif
    return false;
}

/*
 * author:
 *      See if a user is an author of the program
 */
int
author(void)
{
#  ifdef MASTER
    if (wizard) {
        return true;
    }
#  endif
    switch (md_getuid()) {
    case -1:
        return true;
    default:
        return false;
    }
}
#endif

#ifdef CHECKTIME
/*
 * checkout:
 *      Check each CHECKTIME seconds to see if the load is too high
 */

void
checkout(int sig)
{
    int checktime;

    if (too_much()) {
        if (author()) {
            num_checks = 1;
            chmsg("The load is rather high, O exalted one");
        } else if (num_checks++ >= MAX_MSGS) {
            fatal("Sorry.  You took too long.  You are dead\n");
        }
        checktime = (CHECKTIME * 60) / num_checks;
        chmsg(msgs[num_checks - 1], ((double)checktime / 60.0));
    } else {
        if (num_checks) {
            num_checks = 0;
            chmsg("The load has dropped back down.  You have a reprieve");
        }
        checktime = (CHECKTIME * 60);
    }

    md_start_checkout_timer(checktime);
}

/*
 * chmsg:
 *      checkout()'s version of msg.  If we are in the middle of a
 *      shell, do a printf instead of a msg to avoid the refresh.
 */
/* VARARGS1 */

chmsg(char *fmt, int arg)
{
    if (!in_shell) {
        msg(fmt, arg);
    } else {
        printf(fmt, arg);
        putchar('\n');
        fflush(stdout);
    }
}
#endif

/*
 * lock_sc:
 *      lock the rogue lock file.  Return true if the lock is successful.
 */
int
lock_sc(void)
{
    int ret; /* flock return */

    /*
     * do nothing if already locked
     */
    if (locked) {
        return true;
    }

    /*
     * form lock path if needed
     */
    if (lock_path[0] == '\0') {
        form_lock_path();
    }

    /*
     * open lock file if not already open
     */
    if (lock_fd < 0) {
        lock_fd = open(lock_path, O_RDWR | O_CREAT, S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH); /* more 0644 */
        if (lock_fd < 0) {
            /* failed to open and/or create the lock file */
            printf("ERROR: failed to open lock file: %s\n", lock_path);
            fflush(stdout);
            return false;
        }
    }

    /*
     * lock the file
     */
    ret = flock(lock_fd, LOCK_EX);
    if (ret < 0) {
        /* failed to lock */
        printf("ERROR: failed to lock: %s\n", lock_path);
        fflush(stdout);
        return false;
    }

    /*
     * lock successful
     */
    locked = true;
    return true;
}

/*
 * unlock_sc:
 *      Unlock the rogue lock file
 */

void
unlock_sc(void)
{
    int ret; /* flock return */

    /*
     * do nothing if not locked
     */
    if (!locked) {
        return;
    }

    /*
     * do nothing is lock file is not open
     */
    if (lock_fd < 0) {
        locked = false;
        return;
    }

    /*
     * unlock
     */
    ret = flock(lock_fd, LOCK_UN);
    if (ret < 0) {
        /* failed to lock */
        printf("ERROR: failed to unlock: %s\n", lock_path);
        fflush(stdout);
        return;
    }

    /*
     * unlock successful
     */
    locked = false;
    return;
}

/*
 * flush_type:
 *      Flush typeahead for traps, etc.
 */

void
flush_type(void)
{
    flushinp();
}

/*
 * form_home:
 *      Form home path, plus trailing /, if not already formed.
 */

void
form_home(void)
{
    /*
     * do nothing if home string is non-empty
     */
    if (home[0]) {
        return;
    }

    /*
     * get home plus trialing / from environment
     */
    memset(home, 0, sizeof(home)); /* paranoia */
    strlcpy(home, md_gethomedir(), MAXSTR);
    home[MAXSTR] = '\0'; /* paranoia */
    return;
}

/*
 * form_lock_path:
 *      determine rogue score lock path
 */

void
form_lock_path(void)
{
    /*
     * do nothing if lock path string is non-empty
     */
    if (lock_path[0]) {
        return;
    }

    /*
     * determine lock file path
     */
    memset(lock_path, 0, sizeof(lock_path)); /* paranoia */
    strlcpy(lock_path, LOCKPATH, MAXSTR);
    if (lock_path[0] == '\0') { /* paranoia */
        printf("ERROR: LOCKPATH is an empty string!\n");
        fflush(stdout);
        exit(32);
    }
    lock_path[MAXSTR] = '\0'; /* paranoia */
    return;
}

/*
 * form_save_path:
 *      determine rogue save file path
 */

void
form_save_path(void)
{
    /*
     * do nothing if save path string is non-empty
     */
    if (file_name[0]) {
        return;
    }

    /*
     * determine save file path
     */
    memset(file_name, 0, sizeof(file_name)); /* paranoia */
    strlcpy(file_name, SAVEPATH, MAXSTR);
    if (file_name[0] == '\0') { /* paranoia */
        printf("ERROR: SAVEPATH is an empty string!\n");
        fflush(stdout);
        exit(33);
    }
    file_name[MAXSTR] = '\0'; /* paranoia */
    return;
}

/*
 * form_score_path:
 *      determine rogue score file path
 */

void
form_score_path(void)
{
    /*
     * do nothing if score path string is non-empty
     */
    if (score_path[0]) {
        return;
    }

    /*
     * determine score file path
     */
    memset(score_path, 0, sizeof(score_path)); /* paranoia */
    strlcpy(score_path, SCOREPATH, MAXSTR);
    if (score_path[0] == '\0') { /* paranoia */
        printf("ERROR: SCOREPATH is an empty string!\n");
        fflush(stdout);
        exit(34);
    }
    score_path[MAXSTR] = '\0'; /* paranoia */
    return;
}
