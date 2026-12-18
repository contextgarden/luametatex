/*
    See license.txt in the root of this project.
*/

# ifndef LMT_MPSOLVE_H
# define LMT_MPSOLVE_H

/*tex
    Internal declarations of the mpsolve.c unit (split off mppath.c).
    Included by mpinternal.h; the public interface stays in mp.h.
*/

/*tex Function declarations (aligned like mpstrings.h). */

extern void    mp_bound_cubic         (MP mp, mp_knot p, mp_knot q, int c);
extern void    mp_find_direction_time (MP mp, mp_number *ret, mp_number *x_orig, mp_number *y_orig, mp_knot h);
extern void    mp_get_arc_length      (MP mp, mp_number *ret, mp_knot h);
extern mp_knot mp_get_arc_time        (MP mp, mp_number *ret, mp_knot h, mp_number *arc0_orig, int local);
extern void    mp_get_subarc_length   (MP mp, mp_number *ret, mp_knot h, mp_number *first, mp_number *last);
extern int     mp_get_turn_amt        (MP mp, mp_knot w, mp_number *dx, mp_number *dy, int ccw);
extern void    mp_make_choices        (MP mp, mp_knot knots);
extern mp_knot mp_make_envelope       (MP mp, mp_knot c, mp_knot h, int linejoin, int linecap, mp_number *miterlimit);
extern void    mp_move_knot           (MP mp, mp_knot p, mp_knot q);
extern mp_knot mp_path_intersection   (MP mp, mp_knot h, mp_knot hh, int path);
extern mp_knot mp_pen_walk            (MP mp, mp_knot w, int k);
extern void    mp_remove_cubic        (MP mp, mp_knot p);
extern int     mp_solve_path          (MP mp, mp_knot first);
extern void    mp_solve_rising_cubic  (MP mp, mp_number *ret, mp_number *a_orig, mp_number *b_orig, mp_number *c_orig, mp_number *x_orig);
extern void    mp_split_cubic         (MP mp, mp_knot p, mp_number *t);
extern mp_knot mp_split_cubic_knot    (MP mp, mp_knot p, mp_number *t);
extern void    mp_retrace_error       (MP mp);

# endif
