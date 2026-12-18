/*
    See license.txt in the root of this project.
*/

# include "luametatex.h"

/*tex

    Control sequence names and diagnostic messages are variable length strings of eight bit
    characters. Since \PASCAL\ did not have a well-developed string mechanism, \TEX\ did all of its
    string processing by homegrown methods.

    Elaborate facilities for dynamic strings are not needed, so all of the necessary operations can
    be handled with a simple data structure. The array |str_pool| contains all of the (eight-bit)
    bytes off all of the strings, and the array |str_start| contains indices of the starting points
    of each string. Strings are referred to by integer numbers, so that string number |s| comprises
    the characters |str_pool[j]| for |str_start_macro(s) <= j < str_start_macro (s + 1)|. Additional
    integer variables |pool_ptr| and |str_ptr| indicate the number of entries used so far in
    |str_pool| and |str_start|, respectively; locations |str_pool[pool_ptr]| and |str_start_macro
    (str_ptr)| are ready for the next string to be allocated.

    String numbers 0 to |biggest_char| are reserved for strings that correspond to single \UNICODE\
    characters. This is in accordance with the conventions of \WEB\ which converts single-character
    strings into the ASCII code number of the single character involved.

    The stringpool variables are collected in:

*/

string_pool_info lmt_string_pool_state = {
    .string_pool           = NULL,
    .string_pool_data      = {
        .minimum   = min_pool_size,
        .maximum   = max_pool_size,
        .size      = siz_pool_size,
        .step      = stp_pool_size,
        .allocated = 0,
        .itemsize  = sizeof(lstring),
        .top       = 0,
        .ptr       = 0,
        .initial   = 0,
        .offset    = cs_offset_value,
        .extra     = 0, 
    },
    .string_body_data      = {
        .minimum   = min_body_size,
        .maximum   = max_body_size,
        .size      = siz_body_size,
        .step      = stp_body_size,
        .allocated = 0,
        .itemsize  = sizeof(unsigned char),
        .top       = memory_data_unset,
        .ptr       = memory_data_unset,
        .initial   = 0,
        .offset    = 0,
        .extra     = 0, 
    },
    .reserved              = 0,
    .string_max_length     = 0,
    .string_temp           = NULL,
    .string_temp_allocated = 0,
    .string_temp_top       = 0,
};

/*tex

    The array of strings is |string_pool|, the number of the current string being created is
    |str_ptr|, the starting value of |str_ptr| is |init_str_ptr|, and the current string buffer,
    the current index in that buffer, the mallocedsize of |cur_string| and the occupied byte count
    are kept in |cur_string|, |cur_length|, |cur_string_size| and |pool_size|.

    Once a sequence of characters has been appended to |cur_string|, it officially becomes a string
    when the function |make_string| is called. This function returns the identification number of
    the new string as its value.

    Strings end with a zero character which makes \TEX\ string also valid \CCODE\ strings. The
    |string_temp*| fields deal with a temporary string (building).

    The |ptr| is always one ahead. This is kind of a safeguard: an overflow happens already when we
    still assemble a new string.

*/

# define initial_temp_string_slots  256
# define reserved_temp_string_slots   2

static inline void tex_aux_increment_pool_string(int n)
{
    lmt_string_pool_state.string_body_data.allocated += n;
    if lmt_unlikely(lmt_string_pool_state.string_body_data.allocated > lmt_string_pool_state.string_body_data.size) {
        tex_overflow_error("poolbody", lmt_string_pool_state.string_body_data.allocated);
    }
}

static inline void tex_aux_decrement_pool_string(int n)
{
    lmt_string_pool_state.string_body_data.allocated -= n;
}

static void tex_aux_flush_cur_string(void) /* how often, todo: check it */
{
    if (lmt_string_pool_state.string_temp) {
        lmt_memory_free(lmt_string_pool_state.string_temp);
    }
    lmt_string_pool_state.string_temp = NULL;
    lmt_string_pool_state.string_temp_top = 0;
    lmt_string_pool_state.string_temp_allocated = 0;
}

void tex_reset_cur_string(void) /* how often, todo: check it */
{
    /*tex
        The temporary string becomes a pool string (|tex_make_string|) or is handed over to the
        caller (|tex_take_string|) and is then freed with |lmt_memory_free|, so we can't use the
        aligned |aux_*_array| helpers here.
    */
    unsigned char *tmp = lmt_memory_calloc((size_t) initial_temp_string_slots + reserved_temp_string_slots + 1, sizeof(unsigned char));
    if lmt_likely(tmp) {
        lmt_string_pool_state.string_temp = tmp;
        lmt_string_pool_state.string_temp_top = 0;
        lmt_string_pool_state.string_temp_allocated = initial_temp_string_slots;
    } else {
        tex_overflow_error("pool", initial_temp_string_slots);
    }
}

static int tex_aux_room_in_string(int wsize)
{
    /* no callback here */
    if (! lmt_string_pool_state.string_temp) {
        tex_reset_cur_string();
    }
    if ((lmt_string_pool_state.string_temp_top + wsize) > lmt_string_pool_state.string_temp_allocated) {
        unsigned char *tmp = NULL;
        int size = lmt_string_pool_state.string_temp_allocated + lmt_string_pool_state.string_temp_allocated / 5 + STRING_EXTRA_AMOUNT;
        if (size < lmt_string_pool_state.string_temp_top + wsize) {
            size = lmt_string_pool_state.string_temp_top + wsize + STRING_EXTRA_AMOUNT;
        }
        tmp = lmt_memory_realloc(lmt_string_pool_state.string_temp, (size_t) size + reserved_temp_string_slots + 1);
        if lmt_likely(tmp) {
            lmt_string_pool_state.string_temp = tmp;
            memset(tmp + lmt_string_pool_state.string_temp_top, 0, (size_t) size - lmt_string_pool_state.string_temp_top);
        } else {
            tex_overflow_error("pool", size);
        }
        lmt_string_pool_state.string_temp_allocated = size;
    }
    return 1;
}

# define reserved_string_slots 1

/*tex Messy: ptr and top have cs_offset_value included */

void tex_initialize_string_mem(void)
{
    int size;
    if (lmt_main_state.run_state == initializing_state) {
        size = lmt_string_pool_state.string_pool_data.minimum;
        lmt_string_pool_state.string_pool_data.ptr = cs_offset_value;
    } else {
        size = lmt_string_pool_state.string_pool_data.allocated;
        lmt_string_pool_state.string_pool_data.initial = lmt_string_pool_state.string_pool_data.ptr;
    }
    if (size > 0) {
        lstring *pool = aux_allocate_clear_array(sizeof(lstring), size, reserved_string_slots);
        if lmt_likely(pool) {
            lmt_string_pool_state.string_pool = pool;
            lmt_string_pool_state.string_pool_data.allocated = size;
        } else {
            tex_overflow_error("pool", size);
        }
    }
}

void tex_initialize_string_pool(void)
{
    unsigned char *nullstring = lmt_memory_malloc(1);
    int size = lmt_string_pool_state.string_pool_data.allocated;
    if (size && nullstring) {
        /*
            Watch out, |nullstring| is special because it sits at zero and the setters and getters
            use an offset! The length is already zero.
        */
        nullstring[0] = '\0';
        lmt_string_pool_state.string_pool[0].uns = nullstring;
     // lmt_string_pool_state.string_pool[0].len = 0;
        lmt_string_pool_state.string_pool_data.ptr++;
        tex_reset_cur_string();
    } else {
        tex_overflow_error("pool", size);
    }
}

static int tex_aux_room_in_string_pool(int n)
{
    int top = lmt_string_pool_state.string_pool_data.ptr + n;
    if (top > lmt_string_pool_state.string_pool_data.top) {
        lmt_string_pool_state.string_pool_data.top = top;
        top -=  cs_offset_value;
        int needed = top;
        if (top > lmt_string_pool_state.string_pool_data.allocated) {
            lstring *tmp = NULL;
            top = lmt_string_pool_state.string_pool_data.allocated;
            do {
                top += lmt_string_pool_state.string_pool_data.step;
                n -= lmt_string_pool_state.string_pool_data.step;
            } while (n > 0);
            if (top > lmt_string_pool_state.string_pool_data.size) {
                top = lmt_string_pool_state.string_pool_data.size;
            }
            if (top < needed) {
                /*tex the pool maximum was reached: refuse instead of writing out of bounds */
                tex_overflow_error("pool", needed);
                return 0;
            }
            if (top > lmt_string_pool_state.string_pool_data.allocated) {
            //  tmp = aux_reallocate_array(lmt_string_pool_state.string_pool, sizeof(lstring), top, reserved_string_slots);
                tmp = aux_reallocate_clear_array(
                    lmt_string_pool_state.string_pool,
                    sizeof(lstring),
                    top,
                    reserved_string_slots,
                    lmt_string_pool_state.string_pool_data.allocated + reserved_string_slots + 1
                );
                lmt_string_pool_state.string_pool = tmp;
                lmt_string_pool_state.string_pool_data.allocated = top;
            }
            lmt_run_memory_callback("pool", tmp ? 1 : 0);
            if (! tmp) {
                tex_overflow_error("pool", top);
                return 0;
            }
        }
    }
    return 1;
}

/*tex

    Checking for the last one to be the same as the previous one doesn't save much some 10K on a
    \CONTEXT\ format.

*/

strnumber tex_make_string(void)
{
    if (tex_aux_room_in_string(1)) {
        int ptr = lmt_string_pool_state.string_pool_data.ptr;
        lmt_string_pool_state.string_temp[lmt_string_pool_state.string_temp_top] = '\0';
        str_setunsstr(ptr, lmt_string_pool_state.string_temp);
        str_setintlen(ptr, lmt_string_pool_state.string_temp_top);
        str_setmod(ptr, 0);
        tex_aux_increment_pool_string(lmt_string_pool_state.string_temp_top);
        tex_reset_cur_string();
        if (tex_aux_room_in_string_pool(1)) {
            lmt_string_pool_state.string_pool_data.ptr++;
        }
        return ptr;
    } else {
        return get_nullstr();
    }
}

strnumber tex_push_string(const unsigned char *s, int l)
{
    if (tex_aux_room_in_string_pool(1)) {
        char *t = lmt_memory_malloc(sizeof(char) * ((size_t) l + 1));
        if (t) {
            int ptr = lmt_string_pool_state.string_pool_data.ptr;
            memcpy(t, s, l);
            t[l] = '\0';
            str_setchrstr(ptr, t);
            str_setintlen(ptr, l);
            str_setmod(ptr, 0);
            lmt_string_pool_state.string_pool_data.ptr++;
            tex_aux_increment_pool_string(l);
            return ptr;
        }
    }
    return get_nullstr();
}

/*tex

    This one is rarely used, like in |\scantokens|.

*/

char * tex_take_string(int *len)
{
    char *ptr = NULL;
    if (tex_aux_room_in_string(1)) {
        lmt_string_pool_state.string_temp[lmt_string_pool_state.string_temp_top] = '\0';
        ptr = (char *) lmt_string_pool_state.string_temp;
        if (len) {
        // *len = (int) strlen(ptr);
           *len = lmt_string_pool_state.string_temp_top;
        }
        tex_reset_cur_string();
    }
    return ptr;
}

/*tex

    The following subroutine compares string |s| with another string of the same length that appears
    in |buffer| starting at position |k|; the result is |true| if and only if the strings are equal.
    Empirical tests indicate that |str_eq_buf| is used in such a way that it tends to return |true|
    about 80 percent of the time. This function is actually seldom called, only when we mess with
    primitive names in tracing. It evolved over time.

*/

/*

int tex_str_eq_buf(strnumber s, int k, lstring_length l)
{
    if (s >= cs_offset_value) {
        // this is already tested
     // if (str_getlen(s) != l) {
     //     return 0;
     // }
     // if (l == 0) {
     //     return 1;
     // }
        lstring_string str = str_getstr(s);
        lstring_string buf = &lmt_fileio_state.io_buffer[k];
        if (str[0] != buf[0]) {
            return 0;
        }
        return memcmp(str, buf, l) == 0;
    }
    return buffer_to_unichar(k) == (unsigned int) s;
}

*/

int tex_str_eq_buf(strnumber s, int k, lstring_length l)
{
    if (s >= cs_offset_value) {
        // this is already tested
     // if (str_getlen(s) != l) {
     //     return 0;
     // }
     // if (l == 0) {
     //     return 1;
     // }
        lstring_string str = str_getstr(s);
        lstring_string buf = &lmt_fileio_state.io_buffer[k];
        if (str[0] != buf[0]) {
            return 0;
        } if (l == 1) {
            return 1;
        }
        /* memcmp will be optimized with -03 */
        return memcmp(str+1, buf+1, l-1) == 0;
    }
    return buffer_to_unichar(k) == (unsigned int) s;
}

/*tex

    Here is a similar routine, but it compares two strings in the string pool, and it does not
    assume that they have the same length.

    \starttyping
    k = str_getstr(t);
    j = str_getstr(s);
    l = j + str_getlen(s);
    while (j < l) {
        if (*j++ != *k++)
            return 0;
    }
    \stoptyping
*/

int tex_str_eq_str(strnumber s, strnumber t)
{
    if (s >= cs_offset_value) {
        if (t >= cs_offset_value) {
            /* s and t are strings, this is the most likely test */
            return (str_getlen(s) == str_getlen(t)) && ! memcmp(str_getstr(s),str_getstr(t),str_getlen(s));
        } else {
            int length;
            unsigned value = aux_str2uni_len(str_getstr(s), str_getsizlen(s), &length);
            return length == str_getintlen(s) && value == (unsigned) t;
        }
    } else if (t >= cs_offset_value) {
        int length;
        unsigned value = aux_str2uni_len(str_getstr(t), str_getsizlen(t), &length);
        return length == str_getintlen(t) && value == (unsigned) s;
    } else {
        /* s and t are unicode characters */
        return s == t;
    }
}

/*tex A string compare helper: */

int tex_str_eq_cstr(strnumber r, const char *s, size_t l)
{
    if (r == 0) {
        return 0;
    }
    if (l != str_getsizlen(r)) {
        return 0;
    }
    if (l == 0) {
        return 1; /* or just skip this*/
    }
    const char *c = str_getconstr(r);
    if (c[0] != s[0]) {
        return 0;
    }
    return memcmp(c, s, l) == 0;
}

/*tex

    The initial values of |str_pool|, |str_start|, |pool_ptr|, and |str_ptr| are computed set in
    \INITEX\ mode. The first |string_offset| strings are single characters strings matching Unicode.
    There is no point in generating all of these. But |str_ptr| has initialized properly, otherwise
    |print_char| cannot see the difference between characters and strings.

*/

int tex_get_strings_started(void)
{
    tex_reset_cur_string();
    return 1;
}

/*tex

    The string recycling routines. \TEX\ uses 2 upto 4 {\em new} strings when scanning a filename
    in an |\input|, |\openin|, or |\openout| operation. These strings are normally lost because the
    reference to them are not saved after finishing the operation. |search_string| searches through
    the string pool for the given string and returns either 0 or the found string number. However,
    in \LUAMETATEX\ filenames (and font names) are implemented more efficiently so that code is gone.

*/

strnumber tex_maketexstring(const char *s)
{
    if (s && *s) {
        return tex_maketexlstring(s, strlen(s));
    } else {
        return get_nullstr();
    }
}

strnumber tex_maketexlstring(const char *s, size_t l)
{
    if (s && l > 0) {
        int ptr = lmt_string_pool_state.string_pool_data.ptr;
        size_t len = l + 1;
        unsigned char *tmp = lmt_memory_malloc(len);
        if lmt_likely(tmp) {
            str_setsizlen(ptr, l); /* not len! */
            str_setunsstr(ptr, tmp);
            str_setmod(ptr, 0);
            tex_aux_increment_pool_string((int) l);
            memcpy(tmp, s, l);
            tmp[l] = '\0';
            if (tex_aux_room_in_string_pool(1)) {
                lmt_string_pool_state.string_pool_data.ptr += 1;
            }
            return ptr;
        } else {
            tex_overflow_error("string pool", (int) len);
        }
    }
    return get_nullstr();
}

/*tex
    These two functions appends bytes to the current \TEX\ string. There is no checking on what
    gets appended nd as in \LUA\ zero bytes are okay. Unlike the other engines we don't provide
    |^^| escaping, which is already optional in \LUATEX.
*/

void tex_append_string(const unsigned char *s, unsigned l)
{
    if (s && l > 0 && tex_aux_room_in_string(l)) {
        memcpy(lmt_string_pool_state.string_temp + lmt_string_pool_state.string_temp_top, s, l);
        lmt_string_pool_state.string_temp_top += l;
    }
}

void tex_append_char(unsigned char c)
{
    if (tex_aux_room_in_string(1)) {
        lmt_string_pool_state.string_temp[lmt_string_pool_state.string_temp_top++] = (unsigned char) c;
    }
}

char *tex_makeclstring(int s, size_t *len)
{
    if (s < cs_offset_value) {
        *len = (size_t) utf8_size(s);
        return (char *) aux_uni2str((unsigned) s);
    } else {
        size_t l = str_getsizlen(s);
        char *tmp = lmt_memory_malloc(l + 1);
        if lmt_likely(tmp) {
            memcpy(tmp, str_getstr(s), l);
            tmp[l] = '\0';
            *len = l;
            return tmp;
        } else {
            tex_overflow_error("string pool", (int) l);
            *len = 0;
            return NULL;
        }
    }
}

/* 
char *tex_makecstring(int s)
{
    if (s < cs_offset_value) {
        return (char *) aux_uni2str((unsigned) s);
    } else {
        return lmt_memory_strdup((str_getlen(s) > 0) ? (const char *) str_getconstr(s) : "");
    }
}
*/

/*tex 
    I might eventually replace this because in quite some calls we know that we have a pointer in
    string space. We can kind of predict in what cases we are below |cs_offset_value| anyway.
*/

char *tex_makecstring(int s, int *allocated)
{
    *allocated = s < cs_offset_value;
    if (*allocated) {
        return (char *) aux_uni2str((unsigned) s);
    } else {
        return str_getlen(s) > 0 ? str_getchrstr(s) : "";
    }
}

/*tex

    We can save some 150 K on the format file size by using a signed char as length (after checking)
    because the max size of a string in \CONTEXT\ is around 70. A flag could indicate if we use 1 or
    4 bytes for the length. But not yet (pre-roll needed). Dumping and undumping all strings in a
    block (where we need to zero terminate them) doesn't really work out any better. Okay, in the end
    it was done.

*/

/*tex We use the real accessors here, not the macros that use |cs_offset_value|. */

void tex_compact_string_pool(void)
{
    int n_of_strings = lmt_string_pool_state.string_pool_data.ptr - cs_offset_value;
    int max_length = 0;
    for (int j = 1; j < n_of_strings; j++) {
        if (lmt_string_pool_state.string_pool[j].len > (unsigned int) max_length) {
            max_length = (int) lmt_string_pool_state.string_pool[j].len;
        }
    }
    lmt_string_pool_state.string_max_length = max_length;
    tex_print_format("max string length %i, ", max_length);
}

/*tex 
    For short strings we use 0xFF as signal for -1. When we reload a zero length string is 
    also allocated. 
*/

# define max_short_string  250
# define no_short_string   255
# define modes_array_step   64

static int * tex_aux_register_mode(int *modes, int *nofmodes, int *maxnofmodes, int n)
{
    if (! modes) {
        *maxnofmodes += modes_array_step;
        modes = lmt_memory_malloc(*maxnofmodes * sizeof(int));
    } else if (*nofmodes == *maxnofmodes) {
        *maxnofmodes += modes_array_step;
        modes = lmt_memory_realloc(modes, *maxnofmodes * sizeof(int));
    }
    if lmt_likely(modes) {
        modes[*nofmodes] = n;
        *nofmodes += 1;
    } else {
        /* fatal error */
    }
    return modes;
}

void tex_dump_string_pool(dumpstream f)
{
    int n_of_strings = lmt_string_pool_state.string_pool_data.ptr - cs_offset_value;
    int total_length = lmt_string_pool_state.string_body_data.allocated;
    int max_length = lmt_string_pool_state.string_max_length;
    dump_via_int(f, lmt_string_pool_state.string_pool_data.allocated);
    dump_via_int(f, lmt_string_pool_state.string_pool_data.top); /* includes cs_offset_value */
    dump_via_int(f, lmt_string_pool_state.string_pool_data.ptr); /* includes cs_offset_value */
    dump_via_int(f, n_of_strings);
    dump_via_int(f, max_length);
    dump_via_int(f, total_length);
    /* */
    int nofmodes    = 0;
    int maxnofmodes = 0;
    int *modes      = NULL;
    /* */
    if (max_length > 0 && max_length < max_short_string) {
        /*tex We only have short strings. */
        for (int j = 0; j < n_of_strings; j++) {
            unsigned char l = lmt_string_pool_state.string_pool[j].str ? (unsigned char) lmt_string_pool_state.string_pool[j].len : no_short_string;
            dump_uchar(f, l);
            if (l > 0 && lmt_string_pool_state.string_pool[j].str) {
                dump_things(f, *lmt_string_pool_state.string_pool[j].str, l);
                if (lmt_string_pool_state.string_pool[j].mod) {
                    modes = tex_aux_register_mode(modes, &nofmodes, &maxnofmodes, j);
                }
            }
        }
    } else {
        /*tex We also have long strings. */
        for (int j = 0; j < n_of_strings; j++) {
            int l = lmt_string_pool_state.string_pool[j].str ? (int) lmt_string_pool_state.string_pool[j].len : -1;
            dump_int(f, l);
            if (l > 0 && lmt_string_pool_state.string_pool[j].str) {
                dump_things(f, *lmt_string_pool_state.string_pool[j].str, l);
                if (lmt_string_pool_state.string_pool[j].mod) {
                    modes = tex_aux_register_mode(modes, &nofmodes, &maxnofmodes, j);
                }
            }
        }
    }
    dump_int(f, nofmodes);
    if (modes) {
        for (int i = 0; i < nofmodes; i++) {
            int n = modes[i];
            int mode = lmt_string_pool_state.string_pool[n].mod;
            dump_int(f, n);
            dump_int(f, mode);
            # if 0
                if (mode == lstring_active_mode) {
                    printf("1 ACTIVE %i : %s\n",
                        n, lmt_string_pool_state.string_pool[n].str + 3
                    );
                }
            # endif
        }
        lmt_memory_free(modes);
    }
}

void tex_undump_string_pool(undumpstream f)
{
    int n_of_strings;
    int max_length;
    int total_length;
    int allocated, top, ptr;
    undump_int(f, allocated);
    undump_int(f, top); /* includes cs_offset_value */
    undump_int(f, ptr); /* includes cs_offset_value */
    undump_int(f, n_of_strings);
    undump_int(f, max_length);
    undump_int(f, total_length);
    if (allocated < 0 || n_of_strings < 0 || max_length < 0 || total_length < 0
        || n_of_strings > allocated + reserved_string_slots + 1
        || ptr < cs_offset_value || top < ptr || top > allocated + reserved_string_slots + cs_offset_value) {
        tex_fatal_undump_error("string pool");
    }
    lmt_string_pool_state.string_pool_data.allocated = allocated;
    lmt_string_pool_state.string_pool_data.top = top;
    lmt_string_pool_state.string_pool_data.ptr = ptr;
    lmt_string_pool_state.string_max_length = max_length;
    tex_initialize_string_mem();
    {
        int allocated = 0;
        int compact = max_length > 0 && max_length < max_short_string;
        int nofmodes = 0;
        for (int j = 0; j < n_of_strings; j++) {
            int l;
            if (compact) {
                /*tex We only have short strings. */
                unsigned char sl;
                undump_uchar(f, sl);
                l = (sl == no_short_string) ? -1 : sl;
            } else {
                /*tex We also have long strings. */
                undump_int(f, l);
            }
            if (l >= 0) {
                /* we can overflow reserved_string_slots */
                int n = l + 1;
                unsigned char *s = lmt_memory_calloc((size_t) n + reserved_string_slots + 1, sizeof(unsigned char)); /* freed in |tex_flush_str| */
                if lmt_likely(s) {
                    lmt_string_pool_state.string_pool[j].str = (lstring_string) s;
                    undump_things(f, s[0], l);
                    s[l] = '\0';
                    allocated += l;
                } else {
                    tex_overflow_error("string pool", n);
                    l = 0;
                }
            } else {
                l = 0;
            }
            lmt_string_pool_state.string_pool[j].len = (lstring_length) l;
        }
        lmt_string_pool_state.string_body_data.allocated = allocated;
        lmt_string_pool_state.string_body_data.initial = allocated;
        /* */
        undump_int(f, nofmodes);
        for (int i = 0; i < nofmodes; i++) {
            int n, mode;
            undump_int(f, n);
            undump_int(f, mode);
            if (n < 0 || n > lmt_string_pool_state.string_pool_data.top) {
                tex_fatal_undump_error("string pool modes");
            }
            lmt_string_pool_state.string_pool[n].mod = (lstring_mode) mode;
        }
    }
}

/*tex To destroy an already made string, we say |flush_str|. */

void tex_flush_str(strnumber s)
{
    if (s > cs_offset_value) {
        /*tex Don't ever delete the null string! */
        tex_aux_decrement_pool_string(str_getintlen(s));
        str_setlen(s, 0);
        lmt_memory_free(str_getstr(s));
        str_setstr(s, NULL);
        str_setmod(s, 0);
     // string_pool_state.string_pool_data.ptr--;
    }
    /* why a loop and not in previous branch */
    while (! str_getstr((lmt_string_pool_state.string_pool_data.ptr - 1))) {
        lmt_string_pool_state.string_pool_data.ptr--;
    }
}

/*
    In the old filename code we had the following, but I suspect some mem issue there (as we ran
    into GB leaks for thousands of names):

    u = save_cur_string();
    get_x_token();
    restore_cur_string(u);
*/

strnumber tex_save_cur_string(void)
{
    return (lmt_string_pool_state.string_temp_top > 0 ? tex_make_string() : 0);
}

void tex_restore_cur_string(strnumber u)
{
    if (u) {
        /*tex Beware, we have no 0 termination here! */
        int ul = str_getintlen(u);
        tex_aux_flush_cur_string();
        if (tex_aux_room_in_string(ul)) {
            memcpy(lmt_string_pool_state.string_temp, str_getstr(u), ul);
            lmt_string_pool_state.string_temp_allocated = ul;
            lmt_string_pool_state.string_temp_top = ul;
            tex_flush_str(u);
        }
    }
}
