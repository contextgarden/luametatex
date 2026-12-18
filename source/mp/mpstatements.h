/*
    See license.txt in the root of this project.
*/

# ifndef LMT_MPSTATEMENTS_H
# define LMT_MPSTATEMENTS_H

/*tex
    Internal declarations of the mpstatements.c unit (split off mpexpressions.c).
    Included by mpinternal.h; the public interface stays in mp.h.
*/

/*tex Function declarations (aligned like mpstrings.h). */

extern void                mp_do_statement                  (MP mp);
extern void                mp_do_read_or_close              (MP mp, int c);
extern void                mp_do_assignment                 (MP mp);
extern void                worry_about_bad_statement        (MP mp);



extern void mp_make_eq                                      (MP mp, mp_node lhs);

# endif
