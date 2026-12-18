/*
    See license.txt in the root of this project.
*/

# ifndef LMT_MPSHIPOUT_H
# define LMT_MPSHIPOUT_H

extern void                 mp_close_files               (MP mp);
extern void                 mp_close_files_and_terminate (MP mp);
extern void                 mp_do_add_to                 (MP mp);
extern void                 mp_do_message                (MP mp);
extern void                 mp_do_new_internal           (MP mp);
extern void                 mp_final_cleanup             (MP mp);
extern void                 mp_flush_knot_object_pool    (MP mp);
extern void                 mp_flush_shape_object_pool   (MP mp);
extern void                 mp_flush_start_object_pool   (MP mp);
extern void                 mp_flush_stop_object_pool    (MP mp);
extern mp_primitive_data    mp_get_primitive_data        (int i);
extern int                  mp_n_of_primitives           (void);
extern void                 mp_print_capsule             (MP mp, mp_node p);
extern void                 mp_push_boolean_value        (MP mp, int b);
extern void                 mp_push_cmykcolor_value      (MP mp, double c, double m, double y, double k);
extern void                 mp_push_color_value          (MP mp, double r, double g, double b);
extern void                 mp_push_integer_value        (MP mp, int i);
extern void                 mp_push_numeric_value        (MP mp, double n);
extern void                 mp_push_pair_value           (MP mp, double x, double y);
extern void                 mp_push_path_value           (MP mp, mp_knot k);
extern void                 mp_push_string_value         (MP mp, const char *s, int l);
extern void                 mp_push_tokens_value         (MP mp, const char *str, size_t length);
extern void                 mp_push_transform_value      (MP mp, double x, double y, double xx, double xy, double yx, double yy);
extern void                 mp_scan_boolean_value        (MP mp, int primary, int *b);
extern void                 mp_scan_cmykcolor_value      (MP mp, int primary, double *c, double *m, double *y, double *k);
extern void                 mp_scan_color_value          (MP mp, int primary, double *r, double *g, double *b);
extern void                 mp_scan_expr_value           (MP mp, int keep, int *kind);
extern void                 mp_scan_next_value           (MP mp, int keep, int *token, int *mode, int *kind);
extern void                 mp_scan_numeric_value        (MP mp, int primary, double *d);
extern void                 mp_scan_pair_value           (MP mp, int primary, double *x, double *y);
extern void                 mp_scan_path_value           (MP mp, int primary, mp_knot *k);
extern void                 mp_scan_primary              (MP mp);
extern void                 mp_scan_property_value       (MP mp, int keep, int *kind, char **str, int *property, int *detail);
extern int                  mp_scan_string_value         (MP mp, int primary, char **s, size_t *l);
extern void                 mp_scan_symbol_value         (MP mp, int keep, char **s, int expand);
extern void                 mp_scan_token_value          (MP mp, int keep, int *token, int *mode, int *kind);
extern void                 mp_scan_transform_value      (MP mp, int primary, double *x, double *y, double *xx, double *xy, double *yx, double *yy);
extern int                  mp_skip_token_value          (MP mp, int token);
extern int                  mp_bytemap_ensure            (MP mp, int index);
extern int                  mp_bytemap_valid_data        (MP mp, int index);
extern unsigned char        mp_valid_byte                (int value);
extern void                 mp_aux_set_bytemap_channel   (bytemap_data *bytemap, int x, int y, int z, int v);
extern mp_shape_object_node mp_new_shape_object_node     (MP mp);
extern mp_start_object_node mp_new_start_object_node     (MP mp);
extern mp_stop_object_node  mp_new_stop_object_node      (MP mp);
extern mp_knot_object_node  mp_new_knot_object_node      (MP mp);
extern int                  mp_aux_bytemap_allocate      (MP mp, int index, int nx, int ny, int nz, unsigned char *data);

# endif
