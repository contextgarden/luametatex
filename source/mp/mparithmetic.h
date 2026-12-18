/*
    See license.txt in the root of this project.
*/

# ifndef LMT_MPARITHMETIC_H
# define LMT_MPARITHMETIC_H

extern const char    *mp_cmd_mod_string    (MP mp, int c, int m);
extern mp_value_node  mp_const_dependency  (MP mp, mp_number *v);
extern mp_value_node  mp_copy_dep_list     (MP mp, mp_value_node p);
extern void           mp_linear_eq         (MP mp, mp_value_node p, int t);
extern void           mp_make_known        (MP mp, mp_value_node p, mp_value_node q);
extern void           mp_new_dep           (MP mp, mp_node q, mp_variable_type newtype, mp_value_node p, int where);
extern mp_node        mp_new_ring_entry    (MP mp, mp_node p);
extern void           mp_nonlinear_eq      (MP mp, mp_value v, mp_node p, int flush_p);
extern mp_value_node  mp_p_over_v          (MP mp, mp_value_node p, mp_number *v_orig, int t0, int t1);
extern mp_value_node  mp_p_plus_fq         (MP mp, mp_value_node p, mp_number *f, mp_value_node q, mp_variable_type t, mp_variable_type tt);
extern mp_value_node  mp_p_plus_q          (MP mp, mp_value_node p, mp_value_node q, mp_variable_type t);
extern mp_value_node  mp_p_times_v         (MP mp, mp_value_node p, mp_number *v, int t0, int t1, int v_is_scaled);
extern void           mp_print_cmd_mod     (MP mp, int c, int m);
extern void           mp_ring_delete       (MP mp, mp_node p);
extern void           mp_ring_merge        (MP mp, mp_node p, mp_node q);
extern void           mp_show_cmd_mod      (MP mp, int c, int m);
extern mp_value_node  mp_single_dependency (MP mp, mp_node p);

# endif