/*
 * copies of several routines needed for score
 *
 * @(#)smisc.c  4.7 (Berkeley) 02/05/99
 *
 * Rogue: Exploring the Dungeons of Doom
 * Copyright (C) 1980-1983, 1985, 1999 Michael Toy, Ken Arnold and Glenn Wichman
 * All rights reserved.
 *
 * See the file LICENSE for full copyright and licensing information.
 */

#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <ctype.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <stdbool.h>

#include "have_strlcat.h"
#include "have_strlcpy.h"
#include "strl.h"
#include "score.h"

#define MAXLINE 80
#if !defined(MAXMONSTERS)
/* duplicated from rogue.h, because this tool cannot use rogue.h directly */
#  define MAXMONSTERS 26
#endif

typedef struct {
    char *m_name;
} MONST;

char *s_vowelstr(char *str);

static char printbuf[MAXLINE + PAD]; /* buffer for sprintfs */

// clang-format off
static MONST    monsters[MAXMONSTERS] = {
        { "aquator" }, { "bat" }, { "centaur" }, { "dragon" }, { "emu" },
        { "venus flytrap" }, { "griffin" }, { "hobgoblin" }, { "ice monster" },
        { "jabberwock" }, { "kestrel" }, { "leprechaun" }, { "medusa" },
        { "nymph" }, { "orc" }, { "phantom" }, { "quagga" }, { "rattlesnake" },
        { "snake" }, { "troll" }, { "black unicorn" }, { "vampire" }, { "wraith" },
        { "xeroc" }, { "yeti" }, { "zombie" }
};
// clang-format on

/* duplicated external declarations - because including rogue.h brings in too much other stuff */

extern const char encstr[];
extern const char statlist[];

/* external functions from scedit.c */

extern void md_sleep(int s);
extern int md_unlink(char *file);
extern void add_score(void);
extern void del_score(void);
extern int insert_score(SCORE *new);

/*
 * s_encwrite:
 *      Perform an encrypted write
 */
void
s_encwrite(char *start, size_t size, FILE *outf)
{
    const char *e1, *e2;
    char fb;
    int temp;

    e1 = encstr;
    e2 = statlist;
    fb = 0;

    while (size--) {
        putc(*start++ ^ *e1 ^ *e2 ^ fb, outf);
        temp = *e1++;
        fb += temp * *e2++;
        if (*e1 == '\0') {
            e1 = encstr;
        }
        if (*e2 == '\0') {
            e2 = statlist;
        }
    }
}

/*
 * s_encread:
 *      Perform an encrypted read
 */

void
s_encread(char *start, size_t size, int inf)
{
    const char *e1, *e2;
    char fb;
    int temp;
    int read_size;

    fb = 0;

    if ((read_size = read(inf, start, size)) == 0 || read_size == -1) {
        return;
    }

    e1 = encstr;
    e2 = statlist;

    while (size--) {
        *start++ ^= *e1 ^ *e2 ^ fb;
        temp = *e1++;
        fb += temp * *e2++;
        if (*e1 == '\0') {
            e1 = encstr;
        }
        if (*e2 == '\0') {
            e2 = statlist;
        }
    }
}

/*
 * s_killname:
 *      Convert a code to a monster name
 */
char *
s_killname(int monst, int doart)
{
    char *sp;
    int article;

    article = true;
    switch (monst) {
    case 'a':
        sp = "arrow";
        break;
    case 'b':
        sp = "bolt";
        break;
    case 'd':
        sp = "dart";
        break;
    case 's':
        sp = "starvation";
        article = false;
        break;
    case 'h':
        sp = "hypothermia";
        article = false;
        break;
    default:
        if (isupper(monst)) {
            sp = monsters[monst - 'A'].m_name;
        } else {
            sp = "God";
            article = false;
        }
    }
    memset(printbuf, 0, sizeof(printbuf));
    if (doart && article) {
        snprintf(printbuf, sizeof(printbuf), "a%s ", s_vowelstr(sp));
    } else {
        printbuf[0] = '\0';
    }
    strcat(printbuf, sp);
    return printbuf;
}

/*
 * s_vowelstr:
 *      For printfs: if string starts with a vowel, return "n" for an
 *      "an".
 */
char *
s_vowelstr(char *str)
{
    switch (*str) {
    case 'a':
    case 'A':
    case 'e':
    case 'E':
    case 'i':
    case 'I':
    case 'o':
    case 'O':
    case 'u':
    case 'U':
        return "n";
    default:
        return "";
    }
}
