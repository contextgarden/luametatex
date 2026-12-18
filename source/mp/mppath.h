/*
    See license.txt in the root of this project.
*/

# ifndef LMT_MPPATH_H
# define LMT_MPPATH_H

extern mp_knot             mp_append_knot                (MP mp, mp_knot p, double x, double y);
extern void                mp_append_knot_to_cycle       (mp_knot *head, mp_knot k);
extern mp_knot             mp_append_knot_xy             (MP mp, mp_knot p, double x, double y, int type);
extern int                 mp_close_path                 (MP mp, mp_knot q, mp_knot first);
extern int                 mp_close_path_cycle           (MP mp, mp_knot p, mp_knot q);
extern mp_knot             mp_copy_knot                  (MP mp, mp_knot source);
extern mp_knot             mp_copy_path                  (MP mp, mp_knot p);
extern int                 mp_count_dependency           (MP mp, mp_value_node p);
extern mp_knot             mp_new_knot                   (MP mp);
extern void                mp_dash_offset                (MP mp, mp_number *x, mp_dash_node h);
extern void                mp_find_offset                (MP mp, mp_number *x_orig, mp_number *y_orig, mp_knot h);
extern void                mp_flush_dash_pool            (MP mp);
extern void                mp_flush_edge_header_pool     (MP mp);
extern void                mp_flush_knot_pool            (MP mp);
extern void                mp_flush_shape_pool           (MP mp);
extern void                mp_flush_start_pool           (MP mp);
extern void                mp_flush_stop_pool            (MP mp);
extern void                mp_free_dash_node             (MP mp, mp_dash_node p);
extern void                mp_free_path                  (MP mp, mp_knot p);
extern mp_edge_header_node mp_free_shape_node            (MP mp, mp_shape_node p);
extern mp_value_node       mp_get_dep_node               (MP mp, int where);
extern mp_knot             mp_get_pen_circle             (MP mp, mp_number *diam);
extern void                mp_get_pen_scale              (MP mp, mp_number *ret, mp_knot p);
extern mp_knot             mp_htap_ypoc                  (MP mp, mp_knot p);
extern void                mp_init_bbox                  (MP mp, mp_edge_header_node h);
extern void                mp_init_edges                 (MP mp, mp_edge_header_node h);
extern mp_edge_header_node mp_make_dashes                (MP mp, mp_edge_header_node h);
extern void                mp_make_path                  (MP mp, mp_knot h);
extern mp_knot             mp_make_pen                   (MP mp, mp_knot h, int need_hull);
extern void                mp_max_coef                   (MP mp, mp_number *x, mp_value_node p);
extern mp_node             mp_new_bounds_node            (MP mp, mp_knot p, int c);
extern mp_dash_node        mp_new_dash_node              (MP mp);
extern mp_edge_header_node mp_new_edge_header_node       (MP mp);
extern mp_node             mp_new_shape_node             (MP mp, mp_knot p, int type);
extern void                mp_path_bbox                  (MP mp, mp_knot h);
extern void                mp_path_xbox                  (MP mp, mp_knot h);
extern void                mp_path_ybox                  (MP mp, mp_knot h);
extern void                mp_pen_bbox                   (MP mp, mp_knot h);
extern mp_edge_header_node mp_private_edges              (MP mp, mp_edge_header_node h);
extern int                 mp_set_knot_direction         (MP mp, mp_knot q, double x, double y);
extern int                 mp_set_knot_left_control      (MP mp, mp_knot p, double x1, double y1);
extern int                 mp_set_knot_left_curl         (MP mp, mp_knot q, double value);
extern int                 mp_set_knot_left_tension      (MP mp, mp_knot p, double t1);
extern int                 mp_set_knot_right_control     (MP mp, mp_knot p, double x1, double y1);
extern int                 mp_set_knot_right_curl        (MP mp, mp_knot q, double value);
extern int                 mp_set_knot_right_tension     (MP mp, mp_knot p, double t1);
extern int                 mp_set_knot_simple_curl       (MP mp, mp_knot q);
extern int                 mp_set_knot_simple_left_curl  (MP mp, mp_knot q);
extern int                 mp_set_knot_simple_right_curl (MP mp, mp_knot q);
extern int                 mp_set_knotpair_controls      (MP mp, mp_knot p, mp_knot q, double x1, double y1, double x2, double y2);
extern int                 mp_set_knotpair_curls         (MP mp, mp_knot p, mp_knot q, double t1, double t2);
extern int                 mp_set_knotpair_directions    (MP mp, mp_knot p, mp_knot q, double x1, double y1, double x2, double y2);
extern int                 mp_set_knotpair_tensions      (MP mp, mp_knot p, mp_knot q, double t1, double t2);
extern void                mp_simplify_path              (MP mp, mp_knot h);
extern mp_node             mp_skip_one_component         (MP mp, mp_node p);
extern mp_edge_header_node mp_free_graphic_object        (MP mp, mp_node p);
extern void                mp_print_path                 (MP mp, mp_knot h, const char *s, int nuline);
extern mp_knot             mp_aux_new_knot               (MP mp);
extern void                mp_free_knot                  (MP mp, mp_knot p);
extern void                mp_free_knot_list             (MP mp, mp_knot p);
extern void                mp_reallocate_paths           (MP mp, int l);
extern void                mp_reduce_angle               (MP mp, mp_number *a);
extern void                mp_set_controls               (MP mp, mp_knot p, mp_knot q, int k);
extern mp_knot             mp_offset_prep                (MP mp, mp_knot c, mp_knot h);
extern void                mp_print_spec                 (MP mp, mp_knot cur_spec, mp_knot cur_pen, const char *s);
extern mp_knot             mp_insert_knot                (MP mp, mp_knot q, mp_number *x, mp_number *y);
extern void                mp_set_min_max                (MP mp, int v);

extern void mp_do_arc_test(MP mp,
    mp_number *ret, mp_number *dx0, mp_number *dy0, mp_number *dx1,
    mp_number *dy1, mp_number *dx2, mp_number *dy2, mp_number *a_goal
);

# endif
