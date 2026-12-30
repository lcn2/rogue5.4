/*
    state.c - Portable Rogue Save State Code

    Copyright (C) 1999, 2000, 2005 Nicholas J. Kisseberth
    All rights reserved.

    Redistribution and use in source and binary forms, with or without
    modification, are permitted provided that the following conditions
    are met:
    1. Redistributions of source code must retain the above copyright
       notice, this list of conditions and the following disclaimer.
    2. Redistributions in binary form must reproduce the above copyright
       notice, this list of conditions and the following disclaimer in the
       documentation and/or other materials provided with the distribution.
    3. Neither the name(s) of the author(s) nor the names of other contributors
       may be used to endorse or promote products derived from this software
       without specific prior written permission.

    THIS SOFTWARE IS PROVIDED BY THE AUTHOR(S) AND CONTRIBUTORS ``AS IS'' AND
    ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
    IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
    ARE DISCLAIMED.  IN NO EVENT SHALL THE AUTHOR(S) OR CONTRIBUTORS BE LIABLE
    FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
    DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS
    OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION)
    HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
    LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY
    OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF
    SUCH DAMAGE.
*/

#include <stdlib.h>
#include <string.h>
#include <errno.h>

#include "modern_curses.h"
#include "extern.h"
#include "score.h"
#include "rogue.h"

/************************************************************************/
/* Save State Code                                                      */
/************************************************************************/

#define RSID_STATS 0xABCD0001
#define RSID_THING 0xABCD0002
#define RSID_THING_NULL 0xDEAD0002
#define RSID_OBJECT 0xABCD0003
#define RSID_MAGICITEMS 0xABCD0004
#define RSID_KNOWS 0xABCD0005
#define RSID_GUESSES 0xABCD0006
#define RSID_OBJECTLIST 0xABCD0007
#define RSID_BAGOBJECT 0xABCD0008
#define RSID_MONSTERLIST 0xABCD0009
#define RSID_MONSTERSTATS 0xABCD000A
#define RSID_MONSTERS 0xABCD000B
#define RSID_TRAP 0xABCD000C
#define RSID_WINDOW 0xABCD000D
#define RSID_DAEMONS 0xABCD000E
#define RSID_IWEAPS 0xABCD000F
#define RSID_IARMOR 0xABCD0010
#define RSID_SPELLS 0xABCD0011
#define RSID_ILIST 0xABCD0012
#define RSID_HLIST 0xABCD0013
#define RSID_DEATHTYPE 0xABCD0014
#define RSID_CTYPES 0XABCD0015
#define RSID_COORDLIST 0XABCD0016
#define RSID_ROOMS 0XABCD0017

/* upper limit on any restored list of things or objects */
#define RS_MAXLIST (MAXLINES * MAXCOLS)

/* upper limit on the saved screen size in either dimension */
#define RS_MAXWINDIM 1024

#define READSTAT (format_error || read_error)
#define WRITESTAT (write_error)

static int endian = 0x01020304;
#define big_endian (*((char *)&endian) == 0x01)

void
rs_write(FILE *savef, const void *ptr, size_t size)
{
    encwrite(ptr, size, savef);
}

void
rs_read(FILE *savef, void *ptr, size_t size)
{
    size_t got;

    got = encread(ptr, size, savef);

    /* a short read (e.g., truncated save file) must not be silently accepted */
    if (got != size && !encerror()) {
        encseterr(EIO);
    }
}

void
rs_write_int(FILE *savef, int c)
{
    char bytes[4];
    char *buf = (char *)&c;

    if (big_endian) {
        bytes[3] = buf[0];
        bytes[2] = buf[1];
        bytes[1] = buf[2];
        bytes[0] = buf[3];
        buf = bytes;
    }

    rs_write(savef, buf, 4);
}

void
rs_read_int(FILE *savef, int *i)
{
    char bytes[4];
    int input = 0;
    char *buf = (char *)&input;

    rs_read(savef, &input, 4);

    if (encerror()) {
        return;
    }

    if (big_endian) {
        bytes[3] = buf[0];
        bytes[2] = buf[1];
        bytes[1] = buf[2];
        bytes[0] = buf[3];
        buf = bytes;
    }

    *i = *((int *)buf);
}

void
rs_write_uint(FILE *savef, unsigned int c)
{
    char bytes[4];
    char *buf = (char *)&c;

    if (big_endian) {
        bytes[3] = buf[0];
        bytes[2] = buf[1];
        bytes[1] = buf[2];
        bytes[0] = buf[3];
        buf = bytes;
    }

    rs_write(savef, buf, 4);
}

void
rs_read_uint(FILE *savef, unsigned int *i)
{
    char bytes[4];
    int input = 0;
    char *buf = (char *)&input;

    rs_read(savef, &input, 4);

    if (encerror()) {
        return;
    }

    if (big_endian) {
        bytes[3] = buf[0];
        bytes[2] = buf[1];
        bytes[1] = buf[2];
        bytes[0] = buf[3];
        buf = bytes;
    }

    *i = *((unsigned int *)buf);
}

void
rs_write_chars(FILE *savef, const char *c, int cnt)
{
    rs_write_int(savef, cnt);
    rs_write(savef, c, cnt);
}

void
rs_read_chars(FILE *savef, char *i, int cnt)
{
    int value = 0;

    rs_read_int(savef, &value);

    if (!encerror() && (value != cnt || cnt < 0)) {
        encseterr(EILSEQ);
    }

    rs_read(savef, i, cnt);
}

void
rs_write_ints(FILE *savef, int *c, int cnt)
{
    int n = 0;

    rs_write_int(savef, cnt);

    for (n = 0; n < cnt; n++) {
        rs_write_int(savef, c[n]);
    }
}

void
rs_read_ints(FILE *savef, int *i, int cnt)
{
    int n, value = 0;

    rs_read_int(savef, &value);

    if (!encerror() && (value != cnt)) {
        encseterr(EILSEQ);
    }

    for (n = 0; n < cnt; n++) {
        rs_read_int(savef, &i[n]);
    }
}

void
rs_write_marker(FILE *savef, int id)
{
    rs_write_int(savef, id);
}

void
rs_read_marker(FILE *savef, int id)
{
    int nid = 0;

    rs_read_int(savef, &nid);

    if (!encerror() && (id != nid)) {
        encseterr(EILSEQ);
    }
}

/******************************************************************************/

void
rs_write_string(FILE *savef, const char *s)
{
    int len = 0;

    len = (s == NULL) ? 0 : (int)strlen(s) + 1;

    rs_write_int(savef, len);
    rs_write_chars(savef, s, len);
}

void
rs_read_string(FILE *savef, char *s, int max)
{
    int len = 0;

    rs_read_int(savef, &len);

    if (!encerror() && (len < 0 || len > max)) {
        encseterr(EILSEQ);
    }

    memset(s, 0, max);
    rs_read_chars(savef, s, len);
}

void
rs_read_new_string(FILE *savef, char **s)
{
    int len = 0;
    char *buf = 0;

    rs_read_int(savef, &len);

    if (encerror()) {
        return;
    }

    if (len < 0 || len > MAXSTR + 1) {
        encseterr(EILSEQ); /* a forged length must not cause a huge allocation */
        return;
    }

    if (len == 0) {
        buf = NULL; /* it is OK to set buf to NULL when len is 0 */
    } else {
        buf = calloc(len, 1);

        if (buf == NULL) {
            encseterr(ENOMEM);
            return;
        }
    }

    rs_read_chars(savef, buf, len);

    if (encerror() || (len > 0 && buf[len - 1] != '\0')) {
        if (!encerror()) {
            encseterr(EILSEQ);
        }
        free(buf);
        return;
    }

    *s = buf;
}

void
rs_write_string_index(FILE *savef, const char *master[], int max, const char *str)
{
    int i;

    for (i = 0; i < max; i++) {
        if (str == master[i]) {
            rs_write_int(savef, i);
            return;
        }
    }

    rs_write_int(savef, -1);
}

void
rs_read_string_index(FILE *savef, const char *master[], int maxindex, const char **str)
{
    int i = 0;

    rs_read_int(savef, &i);

    if (!encerror() && (i < -1 || i >= maxindex)) {
        encseterr(EILSEQ);
    } else if (!encerror() && i >= 0) {
        *str = master[i];
    } else {
        *str = NULL;
    }
}

void
rs_write_coord(FILE *savef, coord c)
{
    rs_write_int(savef, c.x);
    rs_write_int(savef, c.y);
}

void
rs_read_coord(FILE *savef, coord *c)
{
    coord in = {0, 0};

    rs_read_int(savef, &in.x);
    rs_read_int(savef, &in.y);

    if (!encerror()) {
        c->x = in.x;
        c->y = in.y;
    }
}

void
rs_write_window(FILE *savef, WINDOW *win)
{
    int row, col, height, width;

    width = getmaxx(win);
    height = getmaxy(win);

    rs_write_marker(savef, RSID_WINDOW);
    rs_write_int(savef, height);
    rs_write_int(savef, width);

    for (row = 0; row < height; row++) {
        for (col = 0; col < width; col++) {
            rs_write_int(savef, mvwinch(win, row, col));
        }
    }
}

void
rs_read_window(FILE *savef, WINDOW *win)
{
    int row, col, maxlines = 0, maxcols = 0, value, width, height;

    width = getmaxx(win);
    height = getmaxy(win);

    rs_read_marker(savef, RSID_WINDOW);

    rs_read_int(savef, &maxlines);
    rs_read_int(savef, &maxcols);

    if (encerror()) {
        return;
    }

    /* a forged size must not cause a huge loop */
    if (maxlines < 0 || maxlines > RS_MAXWINDIM || maxcols < 0 || maxcols > RS_MAXWINDIM) {
        encseterr(EILSEQ);
        return;
    }

    for (row = 0; row < maxlines; row++) {
        for (col = 0; col < maxcols; col++) {
            value = 0;
            rs_read_int(savef, &value);
            if (encerror()) {
                return;
            }

            if ((row < height) && (col < width)) {
                mvwaddch(win, row, col, value);
            }
        }
    }
}

/******************************************************************************/

void *
get_list_item(THING *l, int i)
{
    int cnt;

    for (cnt = 0; l != NULL; cnt++, l = l->l_next) {
        if (cnt == i) {
            return (l);
        }
    }

    return (NULL);
}

int
find_list_ptr(THING *l, void *ptr)
{
    int cnt;

    for (cnt = 0; l != NULL; cnt++, l = l->l_next) {
        if (l == ptr) {
            return (cnt);
        }
    }

    return (-1);
}

int
list_size(THING *l)
{
    int cnt;

    for (cnt = 0; l != NULL; cnt++, l = l->l_next)
        ;

    return (cnt);
}

/******************************************************************************/

void
rs_write_stats(FILE *savef, struct stats *s)
{
    rs_write_marker(savef, RSID_STATS);
    rs_write_int(savef, s->s_str);
    rs_write_int(savef, s->s_exp);
    rs_write_int(savef, s->s_class);
    rs_write_int(savef, s->s_arm);
    rs_write_int(savef, s->s_hpt);
    rs_write_chars(savef, s->s_dmg, sizeof(s->s_dmg));
    rs_write_int(savef, s->s_maxhp);
}

void
rs_read_stats(FILE *savef, struct stats *s)
{
    rs_read_marker(savef, RSID_STATS);
    memset(s, 0, sizeof(*s));
    rs_read_int(savef, &s->s_str);
    rs_read_int(savef, &s->s_exp);
    rs_read_int(savef, &s->s_class);
    rs_read_int(savef, &s->s_arm);
    rs_read_int(savef, &s->s_hpt);
    rs_read_chars(savef, s->s_dmg, sizeof(s->s_dmg));
    rs_read_int(savef, &s->s_maxhp);
}

void
rs_write_stone_index(FILE *savef, const STONE master[], int max, const char *str)
{
    int i;

    for (i = 0; i < max; i++) {
        if (str == master[i].st_name) {
            rs_write_int(savef, i);
            return;
        }
    }

    rs_write_int(savef, -1);
}

void
rs_read_stone_index(FILE *savef, const STONE master[], int maxindex, const char **str)
{
    int i = 0;

    rs_read_int(savef, &i);

    if (!encerror() && (i < -1 || i >= maxindex)) {
        encseterr(EILSEQ);
    } else if (!encerror() && i >= 0) {
        *str = master[i].st_name;
    } else {
        *str = NULL;
    }
}

void
rs_write_scrolls(FILE *savef)
{
    int i;

    for (i = 0; i < MAXSCROLLS; i++) {
        rs_write_string(savef, s_names[i]);
    }
}

void
rs_read_scrolls(FILE *savef)
{
    int i;

    for (i = 0; i < MAXSCROLLS; i++) {
        rs_read_new_string(savef, &s_names[i]);
    }
}

void
rs_write_potions(FILE *savef)
{
    int i;

    for (i = 0; i < MAXPOTIONS; i++) {
        rs_write_string_index(savef, rainbow, cNCOLORS, p_colors[i]);
    }
}

void
rs_read_potions(FILE *savef)
{
    int i;

    for (i = 0; i < MAXPOTIONS; i++) {
        rs_read_string_index(savef, rainbow, cNCOLORS, &p_colors[i]);
    }
}

void
rs_write_rings(FILE *savef)
{
    int i;

    for (i = 0; i < MAXRINGS; i++) {
        rs_write_stone_index(savef, stones, cNSTONES, r_stones[i]);
    }
}

void
rs_read_rings(FILE *savef)
{
    int i;

    for (i = 0; i < MAXRINGS; i++) {
        rs_read_stone_index(savef, stones, cNSTONES, &r_stones[i]);
    }
}

void
rs_write_sticks(FILE *savef)
{
    int i;

    for (i = 0; i < MAXSTICKS; i++) {
        if (strcmp(ws_type[i], "staff") == 0) {
            rs_write_int(savef, 0);
            rs_write_string_index(savef, wood, cNWOOD, ws_made[i]);
        } else {
            rs_write_int(savef, 1);
            rs_write_string_index(savef, metal, cNMETAL, ws_made[i]);
        }
    }
}

void
rs_read_sticks(FILE *savef)
{
    int i = 0, list = 0;

    for (i = 0; i < MAXSTICKS; i++) {
        rs_read_int(savef, &list);

        if (list == 0) {
            rs_read_string_index(savef, wood, cNWOOD, &ws_made[i]);
            ws_type[i] = "staff";
        } else {
            rs_read_string_index(savef, metal, cNMETAL, &ws_made[i]);
            ws_type[i] = "wand";
        }
    }
}

void
rs_write_daemons(FILE *savef, struct delayed_action *dlist, int cnt)
{
    int i = 0;
    int func = 0;

    rs_write_marker(savef, RSID_DAEMONS);
    rs_write_int(savef, cnt);

    for (i = 0; i < cnt; i++) {
        if (dlist[i].d_func == rollwand) {
            func = 1;
        } else if (dlist[i].d_func == doctor) {
            func = 2;
        } else if (dlist[i].d_func == stomach) {
            func = 3;
        } else if (dlist[i].d_func == runners) {
            func = 4;
        } else if (dlist[i].d_func == swander) {
            func = 5;
        } else if (dlist[i].d_func == nohaste) {
            func = 6;
        } else if (dlist[i].d_func == unconfuse) {
            func = 7;
        } else if (dlist[i].d_func == unsee) {
            func = 8;
        } else if (dlist[i].d_func == sight) {
            func = 9;
        } else if (dlist[i].d_func == NULL) {
            func = 0;
        } else {
            func = -1;
        }

        rs_write_int(savef, dlist[i].d_type);
        rs_write_int(savef, func);
        rs_write_int(savef, dlist[i].d_arg);
        rs_write_int(savef, dlist[i].d_time);
    }
}

void
rs_read_daemons(FILE *savef, struct delayed_action *dlist, int cnt)
{
    int i = 0;
    int func;
    int value = 0;

    rs_read_marker(savef, RSID_DAEMONS);
    rs_read_int(savef, &value);

    if (!encerror() && (value < 0 || value > cnt)) {
        encseterr(EILSEQ);
        return;
    }

    for (i = 0; i < cnt; i++) {
        dlist[i].d_type = 0;
        rs_read_int(savef, &dlist[i].d_type);
        func = 0;
        rs_read_int(savef, &func);
        dlist[i].d_arg = 0;
        rs_read_int(savef, &dlist[i].d_arg);
        dlist[i].d_time = 0;
        rs_read_int(savef, &dlist[i].d_time);

        if (encerror()) {
            return;
        }

        switch (func) {
        case 1:
            dlist[i].d_func = rollwand;
            break;
        case 2:
            dlist[i].d_func = doctor;
            break;
        case 3:
            dlist[i].d_func = stomach;
            break;
        case 4:
            dlist[i].d_func = runners;
            break;
        case 5:
            dlist[i].d_func = swander;
            break;
        case 6:
            dlist[i].d_func = nohaste;
            break;
        case 7:
            dlist[i].d_func = unconfuse;
            break;
        case 8:
            dlist[i].d_func = unsee;
            break;
        case 9:
            dlist[i].d_func = sight;
            break;
        default:
            dlist[i].d_func = NULL;
            break;
        }

        if (dlist[i].d_func == NULL || dlist[i].d_type < 0 || dlist[i].d_type > 2) {
            dlist[i].d_func = NULL;
            dlist[i].d_type = 0;
            dlist[i].d_arg = 0;
            dlist[i].d_time = 0;
        }
    }
}

void
rs_write_obj_info(FILE *savef, struct obj_info *i, int cnt)
{
    int n;

    rs_write_marker(savef, RSID_MAGICITEMS);
    rs_write_int(savef, cnt);

    for (n = 0; n < cnt; n++) {
        /* oi_name is constant, defined at compile time in all cases */
        rs_write_int(savef, i[n].oi_prob);
        rs_write_int(savef, i[n].oi_worth);
        rs_write_string(savef, i[n].oi_guess);
        rs_write_int(savef, i[n].oi_know);
    }
}

void
rs_read_obj_info(FILE *savef, struct obj_info *mi, int cnt)
{
    int n;
    int value = 0;

    rs_read_marker(savef, RSID_MAGICITEMS);

    rs_read_int(savef, &value);

    if (!encerror() && (value < 0 || value > cnt)) {
        encseterr(EILSEQ);
        return;
    }

    for (n = 0; n < value && !encerror(); n++) {
        /* mi_name is const, defined at compile time in all cases */
        mi[n].oi_prob = 0;
        rs_read_int(savef, &mi[n].oi_prob);
        mi[n].oi_worth = 0;
        rs_read_int(savef, &mi[n].oi_worth);
        rs_read_new_string(savef, &mi[n].oi_guess);
        mi[n].oi_know = 0;
        rs_read_int(savef, &mi[n].oi_know);
    }
}

void
rs_write_room(FILE *savef, struct room *r)
{
    rs_write_coord(savef, r->r_pos);
    rs_write_coord(savef, r->r_max);
    rs_write_coord(savef, r->r_gold);
    rs_write_int(savef, r->r_goldval);
    rs_write_int(savef, r->r_flags);
    rs_write_int(savef, r->r_nexits);
    rs_write_coord(savef, r->r_exit[0]);
    rs_write_coord(savef, r->r_exit[1]);
    rs_write_coord(savef, r->r_exit[2]);
    rs_write_coord(savef, r->r_exit[3]);
    rs_write_coord(savef, r->r_exit[4]);
    rs_write_coord(savef, r->r_exit[5]);
    rs_write_coord(savef, r->r_exit[6]);
    rs_write_coord(savef, r->r_exit[7]);
    rs_write_coord(savef, r->r_exit[8]);
    rs_write_coord(savef, r->r_exit[9]);
    rs_write_coord(savef, r->r_exit[10]);
    rs_write_coord(savef, r->r_exit[11]);
}

void
rs_read_room(FILE *savef, struct room *r)
{
    memset(r, 0, sizeof(*r));
    rs_read_coord(savef, &r->r_pos);
    rs_read_coord(savef, &r->r_max);
    rs_read_coord(savef, &r->r_gold);
    rs_read_int(savef, &r->r_goldval);
    rs_read_int(savef, &r->r_flags);
    rs_read_int(savef, &r->r_nexits);
    rs_read_coord(savef, &r->r_exit[0]);
    rs_read_coord(savef, &r->r_exit[1]);
    rs_read_coord(savef, &r->r_exit[2]);
    rs_read_coord(savef, &r->r_exit[3]);
    rs_read_coord(savef, &r->r_exit[4]);
    rs_read_coord(savef, &r->r_exit[5]);
    rs_read_coord(savef, &r->r_exit[6]);
    rs_read_coord(savef, &r->r_exit[7]);
    rs_read_coord(savef, &r->r_exit[8]);
    rs_read_coord(savef, &r->r_exit[9]);
    rs_read_coord(savef, &r->r_exit[10]);
    rs_read_coord(savef, &r->r_exit[11]);
}

void
rs_write_rooms(FILE *savef, struct room r[], int cnt)
{
    int n = 0;

    rs_write_int(savef, cnt);

    for (n = 0; n < cnt; n++) {
        rs_write_room(savef, &r[n]);
    }
}

void
rs_read_rooms(FILE *savef, struct room *r, int cnt)
{
    int value = 0, n = 0;

    rs_read_int(savef, &value);

    if (!encerror() && (value < 0 || value > cnt)) {
        encseterr(EILSEQ);
    } else {
        for (n = 0; n < value && !encerror(); n++) {
            rs_read_room(savef, &r[n]);
        }
    }
}

void
rs_write_room_reference(FILE *savef, struct room *rp)
{
    int i, room = -1;

    for (i = 0; i < MAXROOMS; i++) {
        if (&rooms[i] == rp) {
            room = i;
        }
    }
    for (i = 0; i < MAXPASS; i++) {
        if (&passages[i] == rp) {
            room = MAXROOMS + i;
        }
    }

    rs_write_int(savef, room);
}

void
rs_read_room_reference(FILE *savef, struct room **rp)
{
    int i = 0;

    rs_read_int(savef, &i);

    if (encerror()) {
        return;
    }

    /* -1 (an older save of a thing in a passage) is fixed up after the map is restored */
    if (i < -1 || i >= MAXROOMS + MAXPASS) {
        encseterr(EILSEQ);
    } else if (i < 0) {
        *rp = NULL;
    } else if (i < MAXROOMS) {
        *rp = &rooms[i];
    } else {
        *rp = &passages[i - MAXROOMS];
    }
}

void
rs_write_monsters(FILE *savef, struct monster *m, int cnt)
{
    int n;

    rs_write_marker(savef, RSID_MONSTERS);
    rs_write_int(savef, cnt);

    for (n = 0; n < cnt; n++) {
        rs_write_stats(savef, &m[n].m_stats);
    }
}

void
rs_read_monsters(FILE *savef, struct monster *m, int cnt)
{
    int value = 0, n = 0;

    rs_read_marker(savef, RSID_MONSTERS);

    rs_read_int(savef, &value);

    if (!encerror() && (value != cnt)) {
        encseterr(EILSEQ);
    } else {
        for (n = 0; n < cnt && !encerror(); n++) {
            rs_read_stats(savef, &m[n].m_stats);
        }
    }
}

void
rs_write_object(FILE *savef, THING *o)
{
    rs_write_marker(savef, RSID_OBJECT);
    rs_write_int(savef, o->_o._o_type);
    rs_write_coord(savef, o->_o._o_pos);
    rs_write_int(savef, o->_o._o_launch);
    rs_write_int(savef, o->_o._o_packch);
    rs_write_chars(savef, o->_o._o_damage, sizeof(o->_o._o_damage));
    rs_write_chars(savef, o->_o._o_hurldmg, sizeof(o->_o._o_hurldmg));
    rs_write_int(savef, o->_o._o_count);
    rs_write_int(savef, o->_o._o_which);
    rs_write_int(savef, o->_o._o_hplus);
    rs_write_int(savef, o->_o._o_dplus);
    rs_write_int(savef, o->_o._o_arm);
    rs_write_int(savef, o->_o._o_flags);
    rs_write_int(savef, o->_o._o_group);
    rs_write_string(savef, o->_o._o_label);
}

void
rs_read_object(FILE *savef, THING *o)
{
    rs_read_marker(savef, RSID_OBJECT);
    rs_read_int(savef, &o->_o._o_type);
    rs_read_coord(savef, &o->_o._o_pos);
    rs_read_int(savef, &o->_o._o_launch);
    rs_read_int(savef, &o->_o._o_packch);
    rs_read_chars(savef, o->_o._o_damage, sizeof(o->_o._o_damage));
    rs_read_chars(savef, o->_o._o_hurldmg, sizeof(o->_o._o_hurldmg));
    rs_read_int(savef, &o->_o._o_count);
    rs_read_int(savef, &o->_o._o_which);
    rs_read_int(savef, &o->_o._o_hplus);
    rs_read_int(savef, &o->_o._o_dplus);
    rs_read_int(savef, &o->_o._o_arm);
    rs_read_int(savef, &o->_o._o_flags);
    rs_read_int(savef, &o->_o._o_group);
    rs_read_new_string(savef, &o->_o._o_label);
}

void
rs_write_object_list(FILE *savef, THING *l)
{
    rs_write_marker(savef, RSID_OBJECTLIST);
    rs_write_int(savef, list_size(l));

    for (; l != NULL; l = l->l_next) {
        rs_write_object(savef, l);
    }
}

void
rs_read_object_list(FILE *savef, THING **list)
{
    int i, cnt = 0;
    THING *l = NULL, *previous = NULL, *head = NULL;

    rs_read_marker(savef, RSID_OBJECTLIST);
    rs_read_int(savef, &cnt);

    if (encerror()) {
        return;
    }

    if (cnt < 0 || cnt > RS_MAXLIST) {
        encseterr(EILSEQ); /* a forged count must not cause huge allocations */
        return;
    }

    for (i = 0; i < cnt && !encerror(); i++) {
        l = new_thing_ptr();

        l->l_prev = previous;

        if (previous != NULL) {
            previous->l_next = l;
        }

        rs_read_object(savef, l);

        if (previous == NULL) {
            head = l;
        }

        previous = l;
    }

    if (l != NULL) {
        l->l_next = NULL;
    }

    *list = head;
}

void
rs_write_object_reference(FILE *savef, THING *list, THING *item)
{
    int i;

    i = find_list_ptr(list, item);

    rs_write_int(savef, i);
}

void
rs_read_object_reference(FILE *savef, THING *list, THING **item)
{
    int i = 0;

    rs_read_int(savef, &i);

    if (!encerror()) {
        *item = get_list_item(list, i);
    } else {
        *item = NULL;
    }
}

int
find_room_coord(const struct room *rmlist, const coord *c, int n)
{
    int i = 0;

    for (i = 0; i < n; i++) {
        if (&rmlist[i].r_gold == c) {
            return (i);
        }
    }

    return (-1);
}

int
find_thing_coord(THING *monlist, const coord *c)
{
    THING *mitem;
    THING *tp;
    int i = 0;

    for (mitem = monlist; mitem != NULL; mitem = mitem->l_next) {
        tp = mitem;

        if (c == &tp->t_pos) {
            return (i);
        }

        i++;
    }

    return (-1);
}

int
find_object_coord(THING *objlist, const coord *c)
{
    THING *oitem;
    THING *obj;
    int i = 0;

    for (oitem = objlist; oitem != NULL; oitem = oitem->l_next) {
        obj = oitem;

        if (c == &obj->o_pos) {
            return (i);
        }

        i++;
    }

    return (-1);
}

void
rs_write_thing(FILE *savef, THING *t)
{
    int i = -1;

    rs_write_marker(savef, RSID_THING);

    if (t == NULL) {
        rs_write_int(savef, 0);
        return;
    }

    rs_write_int(savef, 1);
    rs_write_coord(savef, t->_t._t_pos);
    rs_write_int(savef, t->_t._t_turn);
    rs_write_int(savef, t->_t._t_type);
    rs_write_int(savef, t->_t._t_disguise);
    rs_write_int(savef, t->_t._t_oldch);

    /*
        t_dest can be:
        0,0: NULL
        0,1: location of hero
        1,i: location of a thing (monster)
        2,i: location of an object
        3,i: location of gold in a room

        We need to remember what we are chasing rather than
        the current location of what we are chasing.
    */

    if (t->t_dest == &hero) {
        rs_write_int(savef, 0);
        rs_write_int(savef, 1);
    } else if (t->t_dest != NULL) {
        i = find_thing_coord(mlist, t->t_dest);

        if (i >= 0) {
            rs_write_int(savef, 1);
            rs_write_int(savef, i);
        } else {
            i = find_object_coord(lvl_obj, t->t_dest);

            if (i >= 0) {
                rs_write_int(savef, 2);
                rs_write_int(savef, i);
            } else {
                i = find_room_coord(rooms, t->t_dest, MAXROOMS);

                if (i >= 0) {
                    rs_write_int(savef, 3);
                    rs_write_int(savef, i);
                } else {
                    rs_write_int(savef, 0);
                    rs_write_int(savef, 1); /* chase the hero anyway */
                }
            }
        }
    } else {
        rs_write_int(savef, 0);
        rs_write_int(savef, 0);
    }

    rs_write_int(savef, t->_t._t_flags);
    rs_write_stats(savef, &t->_t._t_stats);
    rs_write_room_reference(savef, t->_t._t_room);
    rs_write_object_list(savef, t->_t._t_pack);
}

void
rs_read_thing(FILE *savef, THING *t)
{
    int listid = 0, index = -1;
    THING *item;

    rs_read_marker(savef, RSID_THING);
    rs_read_int(savef, &index);

    if (encerror()) {
        return;
    }

    if (index == 0) {
        return;
    }

    rs_read_coord(savef, &t->_t._t_pos);
    t->_t._t_turn = 0;
    rs_read_int(savef, &t->_t._t_turn);
    t->_t._t_type = 0;
    rs_read_int(savef, &t->_t._t_type);
    t->_t._t_disguise = 0;
    rs_read_int(savef, &t->_t._t_disguise);
    t->_t._t_oldch = 0;
    rs_read_int(savef, &t->_t._t_oldch);

    /*
        t_dest can be (listid,index):
        0,0: NULL
        0,1: location of hero
        1,i: location of a thing (monster)
        2,i: location of an object
        3,i: location of gold in a room

        We need to remember what we are chasing rather than
        the current location of what we are chasing.
    */

    rs_read_int(savef, &listid);
    rs_read_int(savef, &index);
    t->_t._t_reserved = -1;

    if (encerror()) {
        return;
    }

    if (listid == 0) /* hero or NULL */
    {
        if (index == 1) {
            t->_t._t_dest = &hero;
        } else {
            t->_t._t_dest = NULL;
        }
    } else if (listid == 1) /* monster/thing */
    {
        t->_t._t_dest = NULL;
        t->_t._t_reserved = index;
    } else if (listid == 2) /* object */
    {
        THING *obj;

        item = get_list_item(lvl_obj, index);

        if (item != NULL) {
            obj = item;
            t->_t._t_dest = &obj->o_pos;
        }
    } else if (listid == 3) /* gold */
    {
        if (index < 0 || index >= MAXROOMS) {
            encseterr(EILSEQ);
            return;
        }
        t->_t._t_dest = &rooms[index].r_gold;
    } else {
        t->_t._t_dest = NULL;
    }

    t->_t._t_flags = 0;
    rs_read_int(savef, &t->_t._t_flags);
    rs_read_stats(savef, &t->_t._t_stats);
    rs_read_room_reference(savef, &t->_t._t_room);
    rs_read_object_list(savef, &t->_t._t_pack);
}

void
rs_fix_thing(THING *t)
{
    THING *item;
    THING *tp;

    if (t->t_reserved < 0) {
        return;
    }

    item = get_list_item(mlist, t->t_reserved);

    if (item != NULL) {
        tp = item;
        t->t_dest = &tp->t_pos;
    }
}

void
rs_write_thing_list(FILE *savef, THING *l)
{
    int cnt = 0;

    rs_write_marker(savef, RSID_MONSTERLIST);

    cnt = list_size(l);

    rs_write_int(savef, cnt);

    if (cnt < 1) {
        return;
    }

    while (l != NULL) {
        rs_write_thing(savef, l);
        l = l->l_next;
    }
}

void
rs_read_thing_list(FILE *savef, THING **list)
{
    int i, cnt = 0;
    THING *l = NULL, *previous = NULL, *head = NULL;

    rs_read_marker(savef, RSID_MONSTERLIST);
    rs_read_int(savef, &cnt);

    if (encerror()) {
        return;
    }

    if (cnt < 0 || cnt > RS_MAXLIST) {
        encseterr(EILSEQ); /* a forged count must not cause huge allocations */
        return;
    }

    for (i = 0; i < cnt && !encerror(); i++) {
        l = new_thing_ptr();

        l->l_prev = previous;

        if (previous != NULL) {
            previous->l_next = l;
        }

        rs_read_thing(savef, l);

        if (previous == NULL) {
            head = l;
        }

        previous = l;
    }

    if (l != NULL) {
        l->l_next = NULL;
    }

    *list = head;
}

void
rs_fix_thing_list(THING *list)
{
    THING *item;

    for (item = list; item != NULL; item = item->l_next) {
        rs_fix_thing(item);
    }
}

void
rs_write_thing_reference(FILE *savef, THING *list, THING *item)
{
    int i;

    if (item == NULL) {
        rs_write_int(savef, -1);
    } else {
        i = find_list_ptr(list, item);

        rs_write_int(savef, i);
    }
}

void
rs_read_thing_reference(FILE *savef, THING *list, THING **item)
{
    int i = 0;

    rs_read_int(savef, &i);

    if (encerror()) {
        return;
    }

    if (i == -1) {
        *item = NULL;
    } else {
        *item = get_list_item(list, i);
    }
}

void
rs_write_thing_references(FILE *savef, THING *list, THING *items[], int cnt)
{
    int i;

    for (i = 0; i < cnt; i++) {
        rs_write_thing_reference(savef, list, items[i]);
    }
}

void
rs_read_thing_references(FILE *savef, THING *list, THING *items[], int cnt)
{
    int i;

    for (i = 0; i < cnt; i++) {
        rs_read_thing_reference(savef, list, &items[i]);
    }
}

void
rs_write_places(FILE *savef, PLACE *p, int cnt)
{
    int i = 0;

    for (i = 0; i < cnt; i++) {
        rs_write_int(savef, p[i].p_ch);
        rs_write_int(savef, p[i].p_flags);
        rs_write_thing_reference(savef, mlist, p[i].p_monst);
    }
}

void
rs_read_places(FILE *savef, PLACE *p, int cnt)
{
    int i = 0;

    for (i = 0; i < cnt; i++) {
        rs_read_int(savef, &p[i].p_ch);
        rs_read_int(savef, &p[i].p_flags);
        rs_read_thing_reference(savef, mlist, &p[i].p_monst);
    }
}

/*
 * rs_ok_pos:
 *      true if the coordinate is on the map
 */
static int
rs_ok_pos(const coord *c)
{
    return (c->x >= 0 && c->x < NUMCOLS && c->y >= 0 && c->y < NUMLINES);
}

/*
 * rs_ok_obj:
 *      true if the restored object cannot make the game index outside its tables
 */
static int
rs_ok_obj(const THING *o, int in_pack)
{
    int which = o->o_which;

    if (o->o_count < 0 || (in_pack && (o->o_packch < 'a' || o->o_packch >= 'a' + MAXPACK)) ||
        memchr(o->o_damage, '\0', sizeof(o->o_damage)) == NULL || memchr(o->o_hurldmg, '\0', sizeof(o->o_hurldmg)) == NULL) {
        return (false);
    }
    if (o->o_launch < -1 || o->o_launch > MAXWEAPONS) {
        return (false);
    }

    switch (o->o_type) {
    case POTION:
        return (which >= 0 && which < MAXPOTIONS);
    case SCROLL:
        return (which >= 0 && which < MAXSCROLLS);
    case FOOD:
        return (which == 0 || which == 1);
    case WEAPON:
        return (which >= 0 && which <= MAXWEAPONS);
    case ARMOR:
        return (which >= 0 && which < MAXARMORS);
    case RING:
        return (which >= 0 && which < MAXRINGS);
    case STICK:
        return (which >= 0 && which < MAXSTICKS);
    case AMULET:
    case GOLD:
        return (true);
    default:
        return (false);
    }
}

/*
 * rs_ok_stats:
 *      true if restored stats can be used safely
 */
static int
rs_ok_stats(const struct stats *st, int max_class)
{
    return (st->s_str >= 0 && st->s_str < 32 && st->s_class >= 1 && st->s_class <= max_class &&
            memchr(st->s_dmg, '\0', sizeof(st->s_dmg)) != NULL);
}

/*
 * rs_room_at:
 *      Find the room or passage at a coordinate without roomin()'s abort() and msg()
 */
static struct room *
rs_room_at(const coord *cp)
{
    struct room *rp;

    if (flat(cp->y, cp->x) & F_PASS) {
        return (&passages[flat(cp->y, cp->x) & F_PNUM]);
    }
    for (rp = rooms; rp < &rooms[MAXROOMS]; rp++) {
        if (!(rp->r_flags & ISGONE) && cp->x <= rp->r_pos.x + rp->r_max.x && rp->r_pos.x <= cp->x &&
            cp->y <= rp->r_pos.y + rp->r_max.y && rp->r_pos.y <= cp->y) {
            return (rp);
        }
    }

    return (NULL);
}

/*
 * rs_validate_state:
 *      Check the restored game state for values that would make the game index outside
 *      its tables or follow wild pointers.  Sets EILSEQ on the first problem found.
 */
static void
rs_validate_state(void)
{
    THING *tp;
    int i, j;
    int player_max_class = 0;
    int monster_max_class;

    if (encerror()) {
        return;
    }

    while (e_levels[player_max_class] != 0) {
        player_max_class++;
    }
    if (level < 1 || level > 10000 || max_level < 1 || max_level > 10000 || hungry_state < 0 || hungry_state > 3 ||
        inv_type < INV_OVER || inv_type > INV_CLEAR || inpack < 0 || inpack > MAXPACK || ntraps < 0 || ntraps > MAXTRAPS ||
        n_objs < 0 || (rogo_name_required != false && rogo_name_required != true) || !rs_ok_pos(&stairs) || !rs_ok_pos(&hero) ||
        !rs_ok_stats(&pstats, player_max_class) || !rs_ok_stats(&max_stats, player_max_class)) {
        encseterr(EILSEQ);
        return;
    }
    monster_max_class = max(15, level - 11);
    for (i = 0; i < MAXLINES * MAXCOLS; i++) {
        if ((places[i].p_flags & F_PASS) && (places[i].p_flags & F_PNUM) >= MAXPASS) {
            encseterr(EILSEQ);
            return;
        }
    }
    for (i = 0; i < MAXROOMS + MAXPASS; i++) {
        const struct room *rp = (i < MAXROOMS) ? &rooms[i] : &passages[i - MAXROOMS];

        if (rp->r_nexits < 0 || rp->r_nexits > 12) {
            encseterr(EILSEQ);
            return;
        }
        if (i < MAXROOMS &&
            (!rs_ok_pos(&rp->r_pos) || (!(rp->r_flags & ISGONE) && (rp->r_max.x <= 0 || rp->r_max.x > NUMCOLS - rp->r_pos.x ||
                                                                    rp->r_max.y <= 0 || rp->r_max.y > NUMLINES - rp->r_pos.y)))) {
            encseterr(EILSEQ);
            return;
        }
        for (j = 0; j < rp->r_nexits; j++) {
            if (!rs_ok_pos(&rp->r_exit[j])) {
                encseterr(EILSEQ);
                return;
            }
        }
    }
    for (i = 0; i < MAXPACK; i++) {
        if (pack_used[i] != 0 && pack_used[i] != 1) {
            encseterr(EILSEQ);
            return;
        }
    }

    for (tp = player.t_pack; tp != NULL; tp = tp->l_next) {
        if (!rs_ok_obj(tp, true)) {
            encseterr(EILSEQ);
            return;
        }
    }
    for (tp = lvl_obj; tp != NULL; tp = tp->l_next) {
        if (!rs_ok_obj(tp, false) || !rs_ok_pos(&tp->o_pos)) {
            encseterr(EILSEQ);
            return;
        }
    }
    for (i = 0; i < MAXMONSTERS; i++) {
        if (!rs_ok_stats(&monsters[i].m_stats, 15)) {
            encseterr(EILSEQ);
            return;
        }
    }

    for (tp = mlist; tp != NULL; tp = tp->l_next) {
        if (tp->t_type < 'A' || tp->t_type > 'Z' || !rs_ok_pos(&tp->t_pos) || !rs_ok_stats(&tp->t_stats, monster_max_class)) {
            encseterr(EILSEQ);
            return;
        }
        for (THING *op = tp->t_pack; op != NULL; op = op->l_next) {
            if (!rs_ok_obj(op, false)) {
                encseterr(EILSEQ);
                return;
            }
        }
    }

    if ((cur_ring[LEFT] != NULL && cur_ring[LEFT]->o_type != RING) ||
        (cur_ring[RIGHT] != NULL && cur_ring[RIGHT]->o_type != RING) || (cur_armor != NULL && cur_armor->o_type != ARMOR)) {
        encseterr(EILSEQ);
        return;
    }

    /* things saved while in a passage have no room: derive it from where they stand */
    if (player.t_room == NULL) {
        player.t_room = rs_room_at(&hero);
    }
    for (tp = mlist; tp != NULL; tp = tp->l_next) {
        if (tp->t_room == NULL) {
            tp->t_room = rs_room_at(&tp->t_pos);
        }
    }
    if (player.t_room == NULL) {
        encseterr(EILSEQ);
    }
    for (tp = mlist; tp != NULL; tp = tp->l_next) {
        if (tp->t_room == NULL) {
            encseterr(EILSEQ);
        }
    }
}

int
rs_save_file(FILE *savef)
{
#if !defined(NON_BSD_RN_GENERATOR)
    unsigned int new_seed = 0;
#endif

    encclearerr();

    rs_write_int(savef, noscore);
    rs_write_int(savef, seenstairs);
    rs_write_int(savef, amulet);
    rs_write_int(savef, fight_flush);
    rs_write_int(savef, jump);
    rs_write_int(savef, passgo);
    rs_write_int(savef, see_floor);
    rs_write_int(savef, terse);
    rs_write_int(savef, tombstone);
    rs_write_ints(savef, pack_used, MAXPACK);
    rs_write_chars(savef, file_name, MAXSTR);
    rs_write_chars(savef, huh, MAXSTR);
    rs_write_potions(savef);
    rs_write_rings(savef);
    rs_write_scrolls(savef);
    rs_write_chars(savef, whoami, MAX_USERNAME);
    rs_write_int(savef, rogo_name_required);
    rs_write_sticks(savef);
    rs_write_chars(savef, fruit, MAXSTR);
    rs_write_int(savef, n_objs);
    rs_write_int(savef, ntraps);
    rs_write_int(savef, hungry_state);
    rs_write_int(savef, inpack);
    rs_write_int(savef, inv_type);
    rs_write_int(savef, level);
    rs_write_int(savef, max_level);
    rs_write_int(savef, no_food);
    rs_write_int(savef, food_left);
    rs_write_int(savef, lastscore);
    rs_write_int(savef, no_move);
    rs_write_int(savef, purse);
    rs_write_int(savef, quiet);
    rs_write_int(savef, vf_hit);
#if defined(NON_BSD_RN_GENERATOR)
    rs_write_uint(savef, seed);
#else
    new_seed = (unsigned int)random();
    rs_write_uint(savef, new_seed);
#endif
    rs_write_coord(savef, stairs);
    rs_write_thing(savef, &player);
    rs_write_object_reference(savef, player.t_pack, cur_armor);
    rs_write_object_reference(savef, player.t_pack, cur_ring[0]);
    rs_write_object_reference(savef, player.t_pack, cur_ring[1]);
    rs_write_object_reference(savef, player.t_pack, cur_weapon);
    rs_write_object_list(savef, lvl_obj);
    rs_write_thing_list(savef, mlist);
    rs_write_places(savef, places, MAXLINES * MAXCOLS);
    rs_write_stats(savef, &max_stats);
    rs_write_rooms(savef, rooms, MAXROOMS);
    rs_write_rooms(savef, passages, MAXPASS);
    rs_write_monsters(savef, monsters, MAXMONSTERS);
    rs_write_obj_info(savef, things, NUMTHINGS);
    rs_write_obj_info(savef, arm_info, MAXARMORS);
    rs_write_obj_info(savef, pot_info, MAXPOTIONS);
    rs_write_obj_info(savef, ring_info, MAXRINGS);
    rs_write_obj_info(savef, scr_info, MAXSCROLLS);
    rs_write_obj_info(savef, weap_info, MAXWEAPONS + 1);
    rs_write_obj_info(savef, ws_info, MAXSTICKS);
    rs_write_daemons(savef, &d_list[0], MAXDAEMONS);
    rs_write_int(savef, between);
    rs_write_int(savef, group);
    rs_write_window(savef, stdscr);

    return (encclearerr());
}

int
rs_restore_file(FILE *savef)
{
#if !defined(NON_BSD_RN_GENERATOR)
    unsigned int new_seed = 0;
#endif

    encclearerr();

    {
        /* once wizard mode has been used, scoring stays disabled even across restore */
        int saved_noscore = 0;

        rs_read_int(savef, &saved_noscore);
        noscore = (saved_noscore || noscore || wizard) ? true : false;
    }
    seenstairs = 0;
    rs_read_int(savef, &seenstairs);
    amulet = 0;
    rs_read_int(savef, &amulet);
    fight_flush = 0;
    rs_read_int(savef, &fight_flush);
    jump = 0;
    rs_read_int(savef, &jump);
    passgo = 0;
    rs_read_int(savef, &passgo);
    see_floor = 0;
    rs_read_int(savef, &see_floor);
    terse = 0;
    rs_read_int(savef, &terse);
    tombstone = 0;
    rs_read_int(savef, &tombstone);
    memset(pack_used, 0, sizeof(pack_used));
    rs_read_ints(savef, pack_used, MAXPACK);
    rs_read_chars(savef, file_name, MAXSTR);
    rs_read_chars(savef, huh, MAXSTR);
    rs_read_potions(savef);
    rs_read_rings(savef);
    rs_read_scrolls(savef);
    rs_read_chars(savef, whoami, MAX_USERNAME);
    rogo_name_required = false;
    rs_read_int(savef, &rogo_name_required);
    rs_read_sticks(savef);
    rs_read_chars(savef, fruit, MAXSTR);
    n_objs = 0;
    rs_read_int(savef, &n_objs);
    ntraps = 0;
    rs_read_int(savef, &ntraps);
    hungry_state = 0;
    rs_read_int(savef, &hungry_state);
    inpack = 0;
    rs_read_int(savef, &inpack);
    inv_type = 0;
    rs_read_int(savef, &inv_type);
    level = 0;
    rs_read_int(savef, &level);
    max_level = 0;
    rs_read_int(savef, &max_level);
    no_food = 0;
    rs_read_int(savef, &no_food);
    food_left = 0;
    rs_read_int(savef, &food_left);
    lastscore = 0;
    rs_read_int(savef, &lastscore);
    no_move = 0;
    rs_read_int(savef, &no_move);
    purse = 0;
    rs_read_int(savef, &purse);
    quiet = 0;
    rs_read_int(savef, &quiet);
    vf_hit = 0;
    rs_read_int(savef, &vf_hit);
#if defined(NON_BSD_RN_GENERATOR)
    rs_read_uint(savef, &seed);
#else
    rs_read_uint(savef, &new_seed);
    srandom((unsigned)new_seed);
#endif
    rs_read_coord(savef, &stairs);
    rs_read_thing(savef, &player);
    rs_read_object_reference(savef, player.t_pack, &cur_armor);
    rs_read_object_reference(savef, player.t_pack, &cur_ring[0]);
    rs_read_object_reference(savef, player.t_pack, &cur_ring[1]);
    rs_read_object_reference(savef, player.t_pack, &cur_weapon);
    rs_read_object_list(savef, &lvl_obj);
    rs_read_thing_list(savef, &mlist);
    rs_fix_thing(&player);
    rs_fix_thing_list(mlist);
    rs_read_places(savef, places, MAXLINES * MAXCOLS);
    rs_read_stats(savef, &max_stats);
    rs_read_rooms(savef, rooms, MAXROOMS);
    rs_read_rooms(savef, passages, MAXPASS);
    rs_read_monsters(savef, monsters, MAXMONSTERS);
    rs_read_obj_info(savef, things, NUMTHINGS);
    rs_read_obj_info(savef, arm_info, MAXARMORS);
    rs_read_obj_info(savef, pot_info, MAXPOTIONS);
    rs_read_obj_info(savef, ring_info, MAXRINGS);
    rs_read_obj_info(savef, scr_info, MAXSCROLLS);
    rs_read_obj_info(savef, weap_info, MAXWEAPONS + 1);
    rs_read_obj_info(savef, ws_info, MAXSTICKS);
    rs_read_daemons(savef, d_list, MAXDAEMONS);
    between = 0;
    rs_read_int(savef, &between);
    group = 0;
    rs_read_int(savef, &group);
    rs_read_window(savef, stdscr);
    rs_validate_state();

    return (encclearerr());
}
