/*
    See license.txt in the root of this project.
*/

# ifndef LMT_MPEXPRESSIONS_H
# define LMT_MPEXPRESSIONS_H

extern void    mp_back_expr                                  (MP mp);
extern void    mp_bad_binary                                 (MP mp, mp_node p, int c);
extern void    mp_bad_exp                                    (MP mp, const char *s);
extern void    mp_bad_subscript                              (MP mp);
extern void    mp_bad_unary                                  (MP mp, int c);
extern void    mp_binary_mac                                 (MP mp, mp_node p, mp_node c, mp_symbol n);
extern void    mp_check_delimiter                            (MP mp, mp_symbol l_delim, mp_symbol r_delim);
extern int     mp_cmyk_color_is_known                        (mp_node n);
extern void    mp_do_binary                                  (MP mp, mp_node p, int c);
extern void    mp_do_command_nullary                         (MP mp, int c);
extern void    mp_do_unary                                   (MP mp, int c);
extern int     mp_execute                                    (MP mp, const char *s, size_t l);
extern int     mp_finish                                     (MP mp);
extern void    mp_frac_mult                                  (MP mp, mp_number *n, mp_number *d);
extern void    mp_known_pair                                 (MP mp);
extern void    mp_make_bounding_box                          (MP mp);
extern int     mp_nice_pair                                  (MP mp, mp_node p, int t);
extern mp_knot mp_numeric_to_knot_no                         (MP mp, mp_number x, mp_number y);
extern mp_knot mp_numeric_to_knot_x                          (MP mp, mp_number x, mp_number y);
extern mp_knot mp_numeric_to_knot_xy                         (MP mp, mp_number x, mp_number y);
extern mp_knot mp_numeric_to_knot_y                          (MP mp, mp_number x, mp_number y);
extern char *  mp_obliterated                                (MP mp, mp_node q);
extern int     mp_pair_is_known                              (mp_node n);
extern mp_knot mp_pair_to_knot                               (MP mp);
extern mp_knot mp_pair_to_knot_xy                            (MP mp, mp_number x, mp_number y);
extern void    mp_pair_to_path                               (MP mp);
extern void    mp_print_exp                                  (MP mp, mp_node p, int verbosity);
extern void    mp_recycle_value                              (MP mp, mp_node p);
extern int     mp_rgb_color_is_known                         (mp_node n);
extern int     mp_run                                        (MP mp);
extern mp_node mp_scan_declared_variable                     (MP mp);
extern int     mp_scan_direction                             (MP mp);
extern void    mp_set_cur_exp_knot                           (MP mp, mp_knot n);
extern void    mp_set_cur_exp_str                            (MP mp, mp_string s);
extern void    mp_set_internal                               (MP mp, char *n, char *v, int isstring);
extern mp_node mp_stash_cur_exp                              (MP mp);
extern void    mp_stash_in                                   (MP mp, mp_node p);
extern void    mp_unstash_cur_exp                            (MP mp, mp_node p);
extern void    mp_set_cur_exp_value_number                   (MP mp, mp_number *n);
extern void    mp_display_error                              (MP mp, mp_node p);
extern void    mp_flush_cur_exp                              (MP mp, mp_value v);
extern void    mp_do_equation                                (MP mp);
extern void    mp_bad_lhs                                    (MP mp);
extern void    mp_bad_internal_assignment                    (MP mp, mp_node lhs);
extern void    mp_bad_internal_assignment_precision          (MP mp, mp_node lhs, mp_number *min, mp_number *max);
extern void    mp_bad_expression_assignment                  (MP mp, mp_node lhs);
extern void    mp_do_delimiters                              (MP mp);
extern void    mp_exclaim_inconsistent_equation              (MP mp);
extern void    mp_exclaim_redundant_or_inconsistent_equation (MP mp);

# endif
