/*
    See license.txt in the root of this project.
*/

# ifndef LMT_MPINPUT_H
# define LMT_MPINPUT_H

extern void    mp_back_input            (MP mp);
extern void    mp_begin_file_reading    (MP mp);
extern void    mp_begin_token_list      (MP mp, mp_node p, int t);
extern void    mp_check_expansion_depth (MP mp);
extern mp_node mp_cur_tok               (MP mp);
extern void    mp_end_file_reading      (MP mp);
extern void    mp_end_token_list        (MP mp);
extern void    mp_flush_if_pool         (MP mp);
extern void    mp_flush_loop_pool       (MP mp);
extern void    mp_flush_subst_pool      (MP mp);
extern void    mp_get_clear_symbol      (MP mp);
extern void    mp_get_next              (MP mp);
extern void    mp_get_symbol            (MP mp);
extern void    mp_get_t_next            (MP mp);
extern void    mp_ins_error             (MP mp, const char *msg, const char *hlp);
extern void    mp_install               (MP mp, mp_node r, mp_node q);
extern void    mp_macro_call            (MP mp, mp_node def_ref, mp_node arg_list, mp_symbol macro_name);
extern void    mp_make_exp_copy         (MP mp, mp_node p, int where);
extern void    mp_make_op_def           (MP mp, int code);
extern void    mp_open_write_file       (MP mp, char *s, int n);
extern void    mp_scan_def              (MP mp, int code);
extern void    mp_show_context          (MP mp);
extern int     mp_begin_read_input      (MP mp, char *s, int n);
extern void    mp_stop_iteration        (MP mp);

# endif
