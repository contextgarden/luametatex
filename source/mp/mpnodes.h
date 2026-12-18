/*
    See license.txt in the root of this project.
*/

# ifndef LMT_MPNODES_H
# define LMT_MPNODES_H

extern void           mp_begin_diagnostic_print           (MP mp, const char *s, const char *t, int nuline);
extern void           mp_clear_symbol                     (MP mp, mp_symbol p, int saving);
extern void         * mp_copy_symbols_entry               (const void *p);
extern void           mp_delete_mac_ref                   (MP mp, mp_node p);
extern void         * mp_delete_symbols_entry             (void *p);
extern mp_symbol      mp_lookup_or_create_id              (MP mp, avl_tree symbols, char *str, size_t len, int create);
extern void           mp_do_set_value_str                 (MP mp, mp_token_node tok, mp_string str);
extern void           mp_end_diagnostic                   (MP mp, int blank_line);
extern void         * mp_fetch_symbol                     (MP mp, char *s);
extern void         * mp_fetch_symbol_traverse            (MP mp);
extern mp_node        mp_find_variable                    (MP mp, mp_node t);
extern void           mp_flush_color_pool                 (MP mp);
extern void           mp_flush_pair_pool                  (MP mp);
extern void           mp_flush_save_pool                  (MP mp);
extern void           mp_flush_token_list                 (MP mp, mp_node p);
extern void           mp_flush_token_pool                 (MP mp);
extern void           mp_flush_transform_pool             (MP mp);
extern void           mp_flush_value_pool                 (MP mp);
extern void           mp_flush_variable                   (MP mp, mp_node p, mp_node t, int discard_suffixes);
extern void           mp_free_color_node                  (MP mp, mp_node p);
extern void           mp_free_pair_node                   (MP mp, mp_node p);
extern void           mp_free_symbol_node                 (MP mp, mp_symbol p);
extern void           mp_free_token_node                  (MP mp, mp_node p);
extern void           mp_free_transform_node              (MP mp, mp_node p);
extern void           mp_free_value_node                  (MP mp, mp_node p);
extern mp_symbol      mp_frozen_primitive                 (MP mp, const char *str, int c, int o);
extern mp_value_node  mp_get_attribute_node               (MP mp);
extern mp_node        mp_id_transform                     (MP mp);
extern void           mp_init_color_node                  (MP mp, mp_node p, int type);
extern void           mp_init_pair_node                   (MP mp, mp_node p);
extern void           mp_init_transform_node              (MP mp, mp_node p);
extern int            mp_initialize_symbol_traverse       (MP mp);
extern int            mp_interesting                      (MP mp, mp_node p);
extern int            mp_is_frozen                        (MP mp, mp_symbol sym);
extern void           mp_kill_symbol_traverse             (MP mp);
extern mp_node        mp_new_num_tok                      (MP mp, mp_number *val);
extern void           mp_new_root                         (MP mp, mp_symbol x);
extern mp_node        mp_new_token_node                   (MP mp);
extern void           mp_primitive                        (MP mp, int origin, int legacy, const char *str, int command, int operator);
extern void           mp_print_variable_name              (MP mp, mp_node p);
extern void           mp_save_boundary                    (MP mp);
extern void           mp_save_internal                    (MP mp, int q);
extern void           mp_save_variable                    (MP mp, mp_symbol q);
extern void           mp_show_macro                       (MP mp, mp_node p, mp_node q);
extern void           mp_show_token_list                  (MP mp, mp_node p, mp_node q);
extern void           mp_show_token_list_space            (MP mp, mp_node p, mp_node q);
extern int            mp_type_to_unknown                                  (MP mp, mp_node p);
extern void           mp_unsave                           (MP mp);
extern const char   * mp_valid_knot_state_string          (int n);
extern const char   * mp_valid_knot_type_string           (int n);

/*tex Shared file-scope variables (defined once in mpnodes.c). */

extern const char *      mp_op_string_names[];
extern mp_primitive_data primitivedata[];
extern int               n_of_primitives;
extern int               primitives_max;
extern int               primitives_set;

# endif
