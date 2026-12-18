/*
    See license.txt in the root of this project.
*/

# ifndef LMT_UTILITIES_SERIALIZE_H
# define LMT_UTILITIES_SERIALIZE_H

# include <lua.h>

extern int    double_to_string_f  (double val, char *buf, int n);
extern int    double_to_string_g  (double val, char *buf, int n);
extern int    double_to_string_z  (double val, char *buf, size_t buf_size, int n);
extern int    double_to_string_r  (double val, char *buf);
extern int    double_to_string_m  (double val, char *buf, const char *thousand_sep, size_t thousand_sep_len, char decimal_sep);
extern int    double_to_string_j  (double val, char *dest, size_t dest_size, char exp_char, int req_prec);

extern int    integer_to_string_v (lua_Integer val, char *buf, const char *thousand_sep, size_t thousand_sep_len);

extern int    scaled_to_string_pt (int32_t val, char *buf);

/*tex
    Worst-case output sizes (including the terminating zero) for the unsized formatters,
    assuming a one-byte thousand separator. Callers of these functions must reserve at
    least this much room in their buffer: |double_to_string_f|, |double_to_string_r| and
    |scaled_to_string_pt| never exceed 350 (a double expands to at most 309 digits plus
    sign, dot and a few leading zeros), |double_to_string_m| never exceeds 512 (309 digits
    plus 103 separators), and |integer_to_string_v| never exceeds 32.
*/

# define lmt_serialize_room_number 350
# define lmt_serialize_room_money  512
# define lmt_serialize_room_integer 32

# endif
