/*
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE for full copyright and licensing information.
 *
 * @(#)main.c   4.22 (Berkeley) 02/05/99
 */

#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <time.h>

#include "modern_curses.h"
#include "extern.h"
#include "rogue.h"

/*
 * NOTE: A number of non-main functions were in main.c. However, tools such as findpw and scedit needed them too,
 *       and those tools have their own main() function.  So we moved them into a new common.c file.
 */

/*
 * endit:
 *      Exit the program abnormally.
 */

void
endit(int sig)
{
    NOOP(sig);
    fatal("Okay, bye bye!\n");
    exit(0);
}

/*
 * fatal:
 *      Exit the program, printing a message.
 */

void
fatal(const char *s)
{
    mvaddstr(LINES - 2, 0, s);
    refresh();
    my_exit(20); /*ooo*/
}

/*
 * rnd:
 *      Pick a very random number.
 */
int
rnd(int range)
{
    return range == 0 ? 0 : abs((int)RN) % range;
}

/*
 * roll:
 *      Roll a number of dice
 */
int
roll(int number, int sides)
{
    int dtotal = 0;

    while (number--) {
        dtotal += rnd(sides) + 1;
    }
    return dtotal;
}

/*
 * tstp:
 *      Handle stop and start signals
 */

void
tstp(int ignored)
{
    int y, x;
    int oy, ox;

    NOOP(ignored);

    /*
     * leave nicely
     */
    getyx(curscr, oy, ox);
    mvcur(0, COLS - 1, LINES - 1, 0);
    (void)endwin();
    resetltchars();
    fflush(stdout);
    md_tstpsignal(); /* will send a SIGSTOP signal to ourselves */

    /*
     * start back up again
     */
    md_tstpresume();
    raw();
    noecho();
    keypad(stdscr, 1);
    playltchars();
    clearok(curscr, true);
    wrefresh(curscr);
    getyx(curscr, y, x);
    mvcur(y, x, oy, ox);
    fflush(stdout);
    wmove(curscr, oy, ox);
}

/*
 * playit:
 *      The main loop of the program.  Loop until the game is over,
 *      refreshing things and looking at the proper times.
 */

void
playit(void)
{
    char *opts;

    /*
     * set up defaults for slow terminals
     */

    if (baudrate() <= 1200) {
        terse = true;
        jump = true;
        see_floor = false;
    }

    if (md_hasclreol()) {
        inv_type = INV_CLEAR;
    }

    /*
     * parse environment declaration of options
     */
    if ((opts = getenv("ROGUEOPTS")) != NULL) {
        parse_opts(opts);
    }

    oldpos = hero;
    oldrp = roomin(&hero);
    while (playing) {
        command(); /* Command execution */
    }
    endit(0);
}

/*
 * quit:
 *      Have player make certain, then exit.
 */

void
quit(int sig)
{
    int oy, ox;
    int ch;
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

    NOOP(sig);

    /*
     * Reset the signal in case we got here via an interrupt
     */
    if (!q_comm) {
        mpos = 0;
    }
    getyx(curscr, oy, ox);
    msg("really quit?");
    ch = readchar();
    if (ch == 'y' || ch == 'Y') {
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

        clear();
        mvprintw(LINES - 2, 0, "You quit with %d gold pieces", purse);
        move(LINES - 1, 0);
        refresh();
        score(purse, 1, 0);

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
        my_exit(0);
    } else {
        move(0, 0);
        clrtoeol();
        status();
        move(oy, ox);
        refresh();
        mpos = 0;
        count = 0;
        to_death = false;
    }
    return;
}

/*
 * leave:
 *      Leave quickly, but courteously
 */

void
leave(int sig)
{
    static char buf[BUFSIZ];

    NOOP(sig);

    setbuf(stdout, buf); /* throw away pending output */

    my_exit(0);
}

/*
 * shell:
 *      Let them escape for a while
 */

void
shell(void)
{
    /*
     * Set the terminal back to original mode
     */
    move(LINES - 1, 0);
    refresh();
    (void)endwin();
    resetltchars();
    putchar('\n');
    in_shell = true;
    after = false;
    fflush(stdout);
    /*
     * Fork and do a shell
     */
    md_shellescape();

    noecho();
    raw();
    keypad(stdscr, 1);
    playltchars();
    in_shell = false;
    clearok(stdscr, true);
}

/*
 * my_exit:
 *      Leave the process properly
 */

void
my_exit(int st)
{
    exit(st);
}
