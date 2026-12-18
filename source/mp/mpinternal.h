/*
    See license.txt in the root of this project.
*/
/*
    Shared internal declarations for the mp*.c units (split off the former
    monolithic mp.c). The public interface stays in mp.h; each unit has its own
    header (mpprint.h .. mpshipout.h), included below.
*/

# ifndef LMT_MPINTERNAL_H
# define LMT_MPINTERNAL_H

# include "mp.h"
# include "mpstrings.h"
# include "mpmathscaled.h"
# include "mpmathdouble.h"
# include "mpmathbinary.h"
# include "mpmathdecimal.h"
# include "mpmathposit.h"
# include "mpmathinterval.h"


/*tex Former mp.c top section (macros, variables, forward declarations). */

# define mp_default_banner "This is MPLIB for LuaMetaTeX, version 3.15"



# define mp_inf_t                     mp->math->md_inf_t
# define mp_negative_inf_t            mp->math->md_negative_inf_t

# define mp_arc_tol_k                 mp->math->md_arc_tol_k
# define mp_coef_bound_k              mp->math->md_coef_bound_k
# define mp_coef_bound_minus_1        mp->math->md_coef_bound_minus_1
# define mp_sqrt_8_e_k                mp->math->md_sqrt_8_e_k
# define mp_twelve_ln_2_k             mp->math->md_twelve_ln_2_k
# define mp_twelvebits_3              mp->math->md_twelvebits_3
# define mp_one_k                     mp->math->md_one_k
# define mp_epsilon_t                 mp->math->md_epsilon_t
# define mp_unity_t                   mp->math->md_unity_t
# define mp_zero_t                    mp->math->md_zero_t
# define mp_two_t                     mp->math->md_two_t
# define mp_three_t                   mp->math->md_three_t
# define mp_half_unit_t               mp->math->md_half_unit_t
# define mp_three_quarter_unit_t      mp->math->md_three_quarter_unit_t
# define mp_twentysixbits_sqrt2_t     mp->math->md_twentysixbits_sqrt2_t
# define mp_twentyeightbits_d_t       mp->math->md_twentyeightbits_d_t
# define mp_twentysevenbits_sqrt2_d_t mp->math->md_twentysevenbits_sqrt2_d_t
# define mp_warning_limit_t           mp->math->md_warning_limit_t
# define mp_precision_default         mp->math->md_precision_default
# define mp_precision_min             mp->math->md_precision_min
# define mp_precision_max             mp->math->md_precision_max
# define mp_fraction_one_t            mp->math->md_fraction_one_t
# define mp_fraction_half_t           mp->math->md_fraction_half_t
# define mp_fraction_three_t          mp->math->md_fraction_three_t
# define mp_fraction_four_t           mp->math->md_fraction_four_t
# define mp_one_eighty_deg_t          mp->math->md_one_eighty_deg_t
# define mp_negative_one_eighty_deg_t mp->math->md_negative_one_eighty_deg_t
# define mp_three_sixty_deg_t         mp->math->md_three_sixty_deg_t


# define mp_max_quarterword    0x3FFF
# define mp_max_halfword    0xFFFFFFF

/*tex

The reader should study the following definitions closely. The global variable |math_mode| has four
settings, representing the math value type that will be used in this run. The typedef for |mp_number|
is here because it has to come very early.

*/

# define mp_link(A)       (A)->link
# define mp_type(A)       (A)->type
# define mp_name_type(A)  (A)->name_type
# define mp_set_link(A,B) (A)->link = (mp_node) (B)


# define mp_max_command_code       mp_undefined_cs_command
# define mp_max_pre_command        mp_etex_command
# define mp_min_command            (mp_defined_macro_command + 1)
# define mp_max_statement_command  mp_type_name_command
# define mp_min_primary_command    mp_type_name_command
# define mp_min_suffix_token       mp_internal_command
# define mp_max_suffix_token       mp_numeric_command
# define mp_max_primary_command    mp_plus_or_minus_command
# define mp_min_tertiary_command   mp_plus_or_minus_command
# define mp_max_tertiary_command   mp_tertiary_binary_command
# define mp_min_expression_command mp_left_brace_command
# define mp_max_expression_command mp_equals_command
# define mp_min_secondary_command  mp_and_command
# define mp_max_secondary_command  mp_secondary_binary_command
# define mp_end_of_statement       (cur_cmd > mp_comma_command)


# define mp_unknown_tag 1



# define mp_set_eq_text(A) { \
    (A)->text = B ; \
}
# define mp_set_eq_type(A,B) { \
    (A)->type = B ; \
}
# define mp_set_eq_property(A,B) { \
    (A)->property = B ; \
}
# define mp_set_eq_valent(A,B) { \
    (A)->v.data.node = NULL ; \
    (A)->v.data.indep.serial = B; \
}
# define mp_set_eq_node(A,B) { \
    (A)->v.data.node = B ; \
    (A)->v.data.indep.serial = 0; \
}
# define mp_set_eq_symbol(A,B) { \
    (A)->v.data.node = (mp_node) (B); \
    (A)->v.data.indep.serial = 0; \
}


# define mp_id_lookup(A,B,C,D) mp_lookup_or_create_id((A), mp->symbols, (B), (C), (D))


# define mp_set_value_sym(A,B)    mp_do_set_value_sym   (mp, (mp_token_node) (A), (B))
# define mp_set_value_number(A,B) mp_do_set_value_number(mp, (mp_token_node) (A), &(B))
# define mp_set_value_node(A,B)   mp_do_set_value_node  (mp, (mp_token_node) (A), (B))
# define mp_set_value_str(A,B)    mp_do_set_value_str   (mp, (mp_token_node) (A), (B))
# define mp_set_value_knot(A,B)   mp_do_set_value_knot  (mp, (mp_token_node) (A), (B))


# define mp_get_ref_count(A)   mp_get_indep_value(A)
# define mp_set_ref_count(A,B) mp_set_indep_value(A,B)
# define mp_add_mac_ref(A)     mp_set_ref_count((A), mp_get_ref_count((A))+1)
# define mp_decr_mac_ref(A)    mp_set_ref_count((A), mp_get_ref_count((A))-1)


# define mp_get_attribute_head(A)   mp_do_get_attribute_head(mp, (mp_value_node) (A))
# define mp_set_attribute_head(A,B) mp_do_set_attribute_head(mp, (mp_value_node) (A),(mp_node) (B))
# define mp_get_subscr_head(A)      mp_do_get_subscr_head   (mp, (mp_value_node) (A))
# define mp_set_subscr_head(A,B)    mp_do_set_subscr_head   (mp, (mp_value_node) (A),(mp_node) (B))

/*tex

Setting the |hashloc| field of |end_attr| to a value greater than any legal hash address is done by
assigning $-1$ typecast to |mp_symbol|, hopefully resulting in all bits being set. On systems that
support negative pointer values or where typecasting $-1$ does not result in all bits in a pointer
being set, something else needs to be done.

*/

# define mp_collective_subscript (void *)0 /* code for the attribute |[]| */

# define mp_subscript(A) ((mp_value_node)(A))->subscript

/*tex

Variables of type |pair| will have values that point to four-word nodes containing two numeric
values. The first of these values has |name_type = mp_x_part_operation| and the second has |name_type
= mp_y_part_operation|; the |link| in the first points back to the node whose |value| points to this
four-word node.

*/

# define mp_x_part(A) ((mp_pair_node) (A))->x_part
# define mp_y_part(A) ((mp_pair_node) (A))->y_part
# define mp_z_part(A) ((mp_pair_node) (A))->z_part
# define mp_w_part(A) ((mp_pair_node) (A))->w_part

/*tex

Variables of type |transform| are similar, but in this case their |value| points to a 12-word node
containing six values, identified by |x_part_operation|, |y_part_operation|, |mp_xx_part_operation|,
|mp_xy_part_operation|, |mp_yx_part_operation|, and |mp_yy_part_operation|.

*/

# define mp_tx_part(A) ((mp_transform_node) (A))->tx_part
# define mp_ty_part(A) ((mp_transform_node) (A))->ty_part
# define mp_xx_part(A) ((mp_transform_node) (A))->xx_part
# define mp_xy_part(A) ((mp_transform_node) (A))->xy_part
# define mp_yx_part(A) ((mp_transform_node) (A))->yx_part
# define mp_yy_part(A) ((mp_transform_node) (A))->yy_part

/*tex

Variables of type |color| have 3~values in 6~words identified by |mp_red_part_operation|,
|mp_green_part_operation|, and |mp_blue_part_operation|.

*/

# define mp_red_part(A)     ((mp_color_node) (A))->red_part
# define mp_green_part(A)   ((mp_color_node) (A))->green_part
# define mp_blue_part(A)    ((mp_color_node) (A))->blue_part
# define mp_grey_part(A)    ((mp_color_node) (A))->grey_part
# define mp_cyan_part(A)    ((mp_color_node) (A))->cyan_part
# define mp_magenta_part(A) ((mp_color_node) (A))->magenta_part
# define mp_yellow_part(A)  ((mp_color_node) (A))->yellow_part
# define mp_black_part(A)   ((mp_color_node) (A))->black_part


# define mp_next_knot(A)  (A)->next
# define mp_left_type(A)  (A)->left_type
# define mp_right_type(A) (A)->right_type
# define mp_prev_knot(A)  (A)->prev
# define mp_knot_info(A)  (A)->info


# define mp_originator(A) (A)->originator
# define mp_knotstate(A)  (A)->state

# define mp_minx mp->bbmin[mp_x_code]
# define mp_maxx mp->bbmax[mp_x_code]
# define mp_miny mp->bbmin[mp_y_code]
# define mp_maxy mp->bbmax[mp_y_code]

# define mp_one_third_inf_t mp->math->md_one_third_inf_t

/*tex

The |make_pen| procedure turns a path into a pen by initializing the |prev_knot| pointers and making
sure the knots form a convex polygon. Thus each cubic in the given path becomes a straight line and
the control points are ignored. If the path is not cyclic, the ends are connected by a straight line.

*/

# define mp_copy_pen(mp,A) mp_make_pen(mp, mp_copy_path(mp, (A)),0)

/*tex

The only information required about an elliptical pen is the overall transformation that has been
applied to the original |pencircle|. Since it suffices to keep track of how the three points $(0,0)$,
$(1,0)$, and $(0,1)$ are transformed, an elliptical pen can be stored in a single knot node and
transformed as if it were a path.

*/

# define mp_pen_is_elliptical(A) ((A)==mp_next_knot((A)))

/*tex

The first set of numerical values goes into the header

*/

# define mp_new_number(A)                           mp->math->md_allocate(mp, &(A), mp_scaled_type)
# define mp_new_fraction(A)                         mp->math->md_allocate(mp, &(A), mp_fraction_type)
# define mp_new_angle(A)                            mp->math->md_allocate(mp, &(A), mp_angle_type)
# define mp_new_number_clone(A,B)                   mp->math->md_allocate_clone(mp, &(A), mp_scaled_type, &(B))
# define mp_new_fraction_clone(A,B)                 mp->math->md_allocate_clone(mp, &(A), mp_fraction_type, &(B))
# define mp_new_angle_clone(A,B)                    mp->math->md_allocate_clone(mp, &(A), mp_angle_type, &(B))
# define mp_new_number_from_double(mp,A,B)          mp->math->md_allocate_double(mp, &(A), B)
# define mp_new_number_abs(A,B)                     mp->math->md_allocate_abs(mp, &(A), mp_scaled_type, &(B))
# define mp_new_number_from_div(A,B,C)              mp->math->md_allocate_div(mp, &(A), mp_scaled_type, &(B), &(C))
# define mp_new_number_from_mul(A,B,C)              mp->math->md_allocate_mul(mp, &(A), mp_scaled_type, &(B), &(C))
# define mp_new_number_from_add(A,B,C)              mp->math->md_allocate_add(mp, &(A), mp_scaled_type, &(B), &(C))
# define mp_new_number_from_sub(A,B,C)              mp->math->md_allocate_sub(mp, &(A), mp_scaled_type, &(B), &(C))
# define mp_free_number(A)                          mp->math->md_free(mp, &(A))
# define mp_set_precision()                         mp->math->md_set_precision(mp)
# define mp_free_math()                             mp->math->md_free_math(mp)
# define mp_scan_numeric_token(A)                   mp->math->md_scan_numeric(mp,A)
# define mp_scan_fractional_token(A)                mp->math->md_scan_fractional(mp,A)
# define mp_set_number_from_of_the_way(A,t,B,C)     mp->math->md_from_of_the_way(mp,&(A),&(t),&(B),&(C))
# define mp_set_number_from_int(A,B)                mp->math->md_from_int(&(A),B)
# define mp_set_number_from_scaled(A,B)             mp->math->md_from_scaled(&(A),B)
# define mp_set_number_from_boolean(A,B)            mp->math->md_from_boolean(&(A),B)
# define mp_set_number_from_double(A,B)             mp->math->md_from_double(&(A),B)
# define mp_set_number_from_addition(A,B,C)         mp->math->md_from_addition(&(A),&(B),&(C))
# define mp_set_number_half_from_addition(A,B,C)    mp->math->md_half_from_addition(&(A),&(B),&(C))
# define mp_set_number_from_subtraction(A,B,C)      mp->math->md_from_subtraction(&(A),&(B),&(C))
# define mp_set_number_half_from_subtraction(A,B,C) mp->math->md_half_from_subtraction(&(A),&(B),&(C))
# define mp_set_number_from_div(A,B,C)              mp->math->md_from_div(&(A),&(B),&(C))
# define mp_set_number_from_mul(A,B,C)              mp->math->md_from_mul(&(A),&(B),&(C))
# define mp_set_number_int_div(A,C)                 mp->math->md_from_int_div(&(A),&(A),C)
# define mp_set_number_from_int_mul(A,B,C)          mp->math->md_from_int_mul(&(A),&(B),C)
# define mp_set_number_to_unity(A)                  mp->math->md_clone(&(A), &mp_unity_t)
# define mp_set_number_to_zero(A)                   mp->math->md_clone(&(A), &mp_zero_t)
# define mp_set_number_to_inf(A)                    mp->math->md_clone(&(A), &mp_inf_t)
# define mp_set_number_to_negative_inf(A)           mp->math->md_clone(&(A), &mp_negative_inf_t)
# define mp_init_randoms(A)                         mp->math->md_init_randoms(mp,A)
# define mp_number_tostring(A)                      mp->math->md_tostring(mp,&(A))
# define mp_make_scaled(R,A,B)                      mp->math->md_make_scaled(mp,&(R),&(A),&(B))
# define mp_take_scaled(R,A,B)                      mp->math->md_take_scaled(mp,&(R),&(A),&(B))
# define mp_make_fraction(R,A,B)                    mp->math->md_make_fraction(mp,&(R),&(A),&(B))
# define mp_take_fraction(R,A,B)                    mp->math->md_take_fraction(mp,&(R),&(A),&(B))
# define mp_pyth_add(R,A,B)                         mp->math->md_pyth_add(mp,&(R),&(A),&(B))
# define mp_pyth_add3(R,A,B,C)                      mp->math->md_pyth_add3(mp,&(R),&(A),&(B),&(C))
# define mp_pyth_sub(R,A,B)                         mp->math->md_pyth_sub(mp,&(R),&(A),&(B))
# define mp_power_of(R,A,B)                         mp->math->md_power_of(mp,&(R),&(A),&(B))
# define mp_n_arg(R,A,B)                            mp->math->md_n_arg(mp,&(R),&(A),&(B))
# define mp_m_log(R,A)                              mp->math->md_m_log(mp,&(R),&(A))
# define mp_m_exp(R,A)                              mp->math->md_m_exp(mp,&(R),&(A))
# define mp_m_unif_rand(R,A)                        mp->math->md_m_unif_rand(mp,&(R),&(A))
# define mp_m_norm_rand(R)                          mp->math->md_m_norm_rand(mp,&(R))
# define mp_velocity(R,A,B,C,D,E)                   mp->math->md_velocity(mp,&(R),&(A),&(B),&(C),&(D),&(E))
# define mp_ab_vs_cd(A,B,C,D)                       mp->math->md_ab_vs_cd(&(A),&(B),&(C),&(D))
# define mp_crossing_point(R,A,B,C)                 mp->math->md_crossing_point(mp,&(R),&(A),&(B),&(C))
# define mp_n_sin_cos(A,S,C)                        mp->math->md_sin_cos(mp,&(A),&(S),&(C))
# define mp_square_rt(A,S)                          mp->math->md_sqrt(mp,&(A),&(S))
# define mp_slow_add(R,A,B)                         mp->math->md_slow_add(mp,&(R),&(A),&(B))
# define mp_slow_sub(R,A,B)                         mp->math->md_slow_sub(mp,&(R),&(A),&(B))
# define mp_round_unscaled(A)                       mp->math->md_round_unscaled(&(A))
# define mp_floor_scaled(A)                         mp->math->md_floor_scaled(&(A))
# define mp_fraction_to_round_scaled(A)             mp->math->md_fraction_to_round_scaled(&(A))
# define mp_number_to_int(A)                        mp->math->md_to_int(&(A))
# define mp_number_to_boolean(A)              (int) mp->math->md_to_boolean(&(A))
# define mp_number_to_scaled(A)                     mp->math->md_to_scaled(&(A))
# define mp_number_to_double(A)                     mp->math->md_to_double(&(A))
# define mp_number_negate(A)                        mp->math->md_negate(&(A))
# define mp_number_add(A,B)                         mp->math->md_add(&(A),&(B))
# define mp_number_subtract(A,B)                    mp->math->md_subtract(&(A),&(B))
# define mp_number_half(A)                          mp->math->md_half(&(A))
# define mp_number_double(A)                        mp->math->md_do_double(&(A))
# define mp_number_add_scaled(A,B)                  mp->math->md_add_scaled(&(A),B)
# define mp_number_multiply_int(A,B)                mp->math->md_multiply_int(&(A),B)
# define mp_number_divide_int(A,B)                  mp->math->md_divide_int(&(A),B)
# define mp_number_abs(A)                           mp->math->md_abs(&(A))
# define mp_number_modulo(A,B)                      mp->math->md_modulo(&(A),&(B))
# define mp_number_non_equal_abs(A,B)               mp->math->md_non_equal_abs(&(A),&(B))
# define mp_number_odd(A)                           mp->math->md_odd(&(A))
# define mp_number_equal(A,B)                       mp->math->md_equal(&(A),&(B))
# define mp_number_greater(A,B)                     mp->math->md_greater(&(A),&(B))
# define mp_number_less(A,B)                        mp->math->md_less(&(A),&(B))
# define mp_number_clone(A,B)                       mp->math->md_clone(&(A),&(B))
# define mp_number_negated_clone(A,B)               mp->math->md_negated_clone(&(A),&(B))
# define mp_number_abs_clone(A,B)                   mp->math->md_abs_clone(&(A),&(B))
# define mp_number_swap(A,B)                        mp->math->md_swap(&(A),&(B));
# define mp_convert_scaled_to_angle(A)              mp->math->md_scaled_to_angle(&(A));
# define mp_convert_angle_to_scaled(A)              mp->math->md_angle_to_scaled(&(A));
# define mp_convert_fraction_to_scaled(A)           mp->math->md_fraction_to_scaled(&(A));
# define mp_convert_scaled_to_fraction(A)           mp->math->md_scaled_to_fraction(&(A));

# define mp_number_zero(A)           mp_number_equal(A, mp_zero_t)
# define mp_number_infinite(A)       mp_number_equal(A, mp_inf_t)
# define mp_number_unity(A)          mp_number_equal(A, mp_unity_t)
# define mp_number_negative(A)       mp_number_less(A, mp_zero_t)
# define mp_number_nonnegative(A)    (! mp_number_negative(A))
# define mp_number_positive(A)       mp_number_greater(A, mp_zero_t)
# define mp_number_nonpositive(A)    (! mp_number_positive(A))
# define mp_number_nonzero(A)        (! mp_number_zero(A))
# define mp_number_greaterequal(A,B) (! mp_number_less(A,B))
# define mp_number_lessequal(A,B)    (! mp_number_greater(A,B))


//define bm_current_y(ny,y)  (ny-y-1)
# define bytemap_path_max_k 0x400000 /*tex Max knots in a bytemap path: 4M, already large. */
//define bm_first_y(ny,y,dy) (bm_current_y(ny,y)-dy+1)
//define bm_last_y(ny,y,dy)  (bm_current_y(ny,y)-1)

# define mp_path_ptr(A)         (A)->path
# define mp_pen_ptr(A)          (A)->pen
# define mp_dash_ptr(A)         ((mp_shape_node) (A))->dash
# define mp_line_cap(A)         ((mp_shape_node) (A))->linecap
# define mp_line_join(A)        ((mp_shape_node) (A))->linejoin
# define mp_miterlimit(A)       ((mp_shape_node) (A))->miterlimit
# define mp_curvature(A)        ((mp_shape_node) (A))->curvature
# define mp_set_linecap(A,B)    ((mp_shape_node) (A))->linecap = (unsigned char) (B)
# define mp_set_linejoin(A,B)   ((mp_shape_node) (A))->linejoin = (unsigned char) (B)
# define mp_set_curvature(A,B)  ((mp_shape_node) (A))->curvature = (unsigned char) (B)
# define mp_set_accuracy(A,B)   ((mp_shape_node) (A))->accuracy = (unsigned char) (B)
# define mp_set_mesh(A,B)       ((mp_shape_node) (A))->mesh = (short) (B)
# define mp_set_bytemap(A,B)    ((mp_shape_node) (A))->bytemap = (short) (B)
# define mp_set_maskmap(A,B)    ((mp_shape_node) (A))->maskmap = (short) (B)
# define mp_pre_script(A)       ((mp_shape_node) (A))->pre_script
# define mp_post_script(A)      ((mp_shape_node) (A))->post_script
# define mp_color_model(A)      ((mp_shape_node) (A))->color_model
# define mp_stacking(A)         ((mp_shape_node) (A))->stacking
# define mp_pen_type(A)         ((mp_shape_node) (A))->pen_type
# define mp_cyan_color(A)       ((mp_shape_node) (A))->cyan
# define mp_magenta_color(A)    ((mp_shape_node) (A))->magenta
# define mp_yellow_color(A)     ((mp_shape_node) (A))->yellow
# define mp_black_color(A)      ((mp_shape_node) (A))->black
# define mp_red_color(A)        ((mp_shape_node) (A))->red
# define mp_green_color(A)      ((mp_shape_node) (A))->green
# define mp_blue_color(A)       ((mp_shape_node) (A))->blue
# define mp_gray_color(A)       ((mp_shape_node) (A))->grey
# define mp_grey_color(A)       ((mp_shape_node) (A))->grey

# define mp_has_color(A)        ((A)->type <  mp_start_clip_node_type)
# define mp_has_script(A)       ((A)->type <= mp_start_bounds_node_type)
# define mp_has_pen(A)          ((A)->type <= mp_stroked_node_type)

# define mp_is_start_or_stop(A) ((A)->type >= mp_start_clip_node_type)
# define mp_is_stop(A)          ((A)->type >= mp_stop_clip_node_type)


/* still needed ? */

# define mp_get_dash_list(A)   (mp_dash_node) (((mp_dash_node) (A))->link)
# define mp_set_dash_list(A,B) ((mp_dash_node) (A))->link = (mp_dash_node) ((B))


# define mp_bblast(A)    ((mp_edge_header_node) (A))->bblast
# define mp_edge_list(A) ((mp_edge_header_node) (A))->list

/*tex

The only other entries in an edge header are a reference count in the first word and a pointer to the
tail of the object list in the last word.

*/

# define mp_obj_tail(A)       ((mp_edge_header_node) (A))->obj_tail
# define mp_edge_ref_count(A) ((mp_edge_header_node) (A))->ref_count

/*tex

Here is how edge structures are deleted. The process can be recursive because of the need to
dereference edge structures that are used as dash patterns.

*/

# define mp_add_edge_ref(mp,A) mp_edge_ref_count((A)) += 1

# define mp_delete_edge_ref(mp,A) { \
    if (mp_edge_ref_count((A)) == 0) { \
        mp_free_edges(mp, (mp_edge_header_node) (A)); \
    } else { \
        mp_edge_ref_count((A)) -= 1; \
    } \
}

/*tex

We stash |p| in |dash_info(d)| if |mp_dash_ptr(p) <> 0| so that subsequent processing can handle the
case where the pen stroke |p| is itself dashed.

*/

# define mp_dash_info(A) ((mp_dash_node) (A))->dash_info


# define zero_offset 0

/*tex

After setting |p := mp_link(p)|, either |join_type = 1| or |q = mp_link(p)|. For very small angles,
adding a knot is unnecessary and would cause numerical problems, so we just set |r := NULL| in that
case.

*/

# define mp_near_zero_angle_k mp->math->md_near_zero_angle_t


# define bisect_int_packets      20
# define bisect_int_step          5

# define bisect_stack_size     1500 /* so a mulitple of 20 */

# define stack_1(A)   mp->bisect_stack[(A)]
# define stack_2(A)   mp->bisect_stack[(A)+1]
# define stack_3(A)   mp->bisect_stack[(A)+2]
# define stack_min(A) mp->bisect_stack[(A)+3]
# define stack_max(A) mp->bisect_stack[(A)+4]

# define u_packet(A) ((A)- 5)
# define v_packet(A) ((A)-10)
# define x_packet(A) ((A)-15)
# define y_packet(A) ((A)-20)

# define l_packets (mp->bisect_ptr - bisect_int_packets)
# define r_packets  mp->bisect_ptr

# define ul_packet u_packet(l_packets)
# define vl_packet v_packet(l_packets)
# define xl_packet x_packet(l_packets)
# define yl_packet y_packet(l_packets)
# define ur_packet u_packet(r_packets)
# define vr_packet v_packet(r_packets)
# define xr_packet x_packet(r_packets)
# define yr_packet y_packet(r_packets)

# define u1l stack_1(ul_packet)
# define u2l stack_2(ul_packet)
# define u3l stack_3(ul_packet)
# define v1l stack_1(vl_packet)
# define v2l stack_2(vl_packet)
# define v3l stack_3(vl_packet)
# define x1l stack_1(xl_packet)
# define x2l stack_2(xl_packet)
# define x3l stack_3(xl_packet)
# define y1l stack_1(yl_packet)
# define y2l stack_2(yl_packet)
# define y3l stack_3(yl_packet)
# define u1r stack_1(ur_packet)
# define u2r stack_2(ur_packet)
# define u3r stack_3(ur_packet)
# define v1r stack_1(vr_packet)
# define v2r stack_2(vr_packet)
# define v3r stack_3(vr_packet)
# define x1r stack_1(xr_packet)
# define x2r stack_2(xr_packet)
# define x3r stack_3(xr_packet)
# define y1r stack_1(yr_packet)
# define y2r stack_2(yr_packet)
# define y3r stack_3(yr_packet)

# define stack_dx  mp->bisect_stack[mp->bisect_ptr    ]
# define stack_dy  mp->bisect_stack[mp->bisect_ptr + 1]
# define stack_tol mp->bisect_stack[mp->bisect_ptr + 2]
# define stack_uv  mp->bisect_stack[mp->bisect_ptr + 3]
# define stack_xy  mp->bisect_stack[mp->bisect_ptr + 4]

# define bisect_int_increment (bisect_int_packets + bisect_int_packets + bisect_int_step)


# define mp_max_patience 5000

/*tex

The given cubics $B(w_0,w_1,w_2,w_3;t)$ and $B(z_0,z_1,z_2,z_3;t)$ are specified in adjacent knot
nodes |(p,mp_link(p))| and |(pp,mp_link(pp))|, respectively.

*/

# define half(A) ((A)/2)


# define mp_intersection_run_shift 8

# define mp_get_indep_scale(A)   ((mp_value_node) (A))->data.indep.scale
# define mp_set_indep_scale(A,B) ((mp_value_node) (A))->data.indep.scale = (B)
# define mp_get_indep_value(A)   ((mp_value_node) (A))->data.indep.serial
# define mp_set_indep_value(A,B) ((mp_value_node) (A))->data.indep.serial = (B)


# define mp_get_dep_value(A)   ((mp_value_node) (A))->data.n
# define mp_get_dep_list(A)    ((mp_value_node) (A))->attr_head
# define mp_get_prev_dep(A)    ((mp_value_node) (A))->subscr_head
# define mp_get_dep_info(A)    ((mp_node) ((mp_value_node) (A))->parent)
# define mp_set_dep_value(A,B) do_set_dep_value(mp,(A),&(B))
# define mp_set_dep_list(A,B)  ((mp_value_node) (A))->attr_head = (mp_node) (B)
# define mp_set_prev_dep(A,B)  ((mp_value_node) (A))->subscr_head = (mp_node) (B)
# define mp_set_dep_info(A,B)  ((mp_value_node) (A))->parent = (mp_node) (B)


# define mp_independent_needing_fix 0


# define mp_fraction_threshold_k      mp->math->md_fraction_threshold_t
# define mp_half_fraction_threshold_k mp->math->md_half_fraction_threshold_t
# define mp_scaled_threshold_k        mp->math->md_scaled_threshold_t
# define mp_half_scaled_threshold_k   mp->math->md_half_scaled_threshold_t
# define mp_p_over_v_threshold_k      mp->math->md_p_over_v_threshold_t

# define mp_independent_being_fixed   1


# define two_to_the(A) (mp_scaled_t) (1 << (unsigned) (A))

# define cur_cmd               mp->cur_mod_->command
# define cur_mod               (int) mp_number_to_scaled(mp->cur_mod_->data.n)
# define cur_mod_number        mp->cur_mod_->data.n
# define cur_mod_node          mp->cur_mod_->data.node
# define cur_mod_str           mp->cur_mod_->data.str
# define cur_sym               mp->cur_mod_->data.sym
# define cur_sym_mod           mp->cur_mod_->name_type

# define set_cur_cmd(A)        mp->cur_mod_->command = (A)
# define set_cur_mod(A)        mp_set_number_from_scaled(mp->cur_mod_->data.n, (A))
# define set_cur_mod_number(A) mp_number_clone(mp->cur_mod_->data.n, (A))
# define set_cur_mod_node(A)   mp->cur_mod_->data.node = (A)
# define set_cur_mod_str(A)    mp->cur_mod_->data.str = (A)
# define set_cur_sym(A)        mp->cur_mod_->data.sym = (A)
# define set_cur_sym_mod(A)    mp->cur_mod_->name_type = (A)


# define mp_input_index    mp->cur_input.index_field
# define mp_input_start    mp->cur_input.start_field
# define mp_input_limit    mp->cur_input.limit_field
# define mp_input_name     mp->cur_input.name_field
# define mp_input_location mp->cur_input.loc_field


# define mp_input_from_terminal (mp_string) 0
# define mp_input_from_file     (mp_string) 1
# define mp_input_from_tokens   (mp_string) 2

# define mp_input_last_special mp_input_from_tokens


# define mp_input_file mp->input_files[mp_input_index]
# define mp_input_line mp->input_lines[mp_input_index]


# define nloc   mp->cur_input.nloc_field
# define nstart mp->cur_input.nstart_field

# define token_type      mp_input_index
# define token_state     (mp_input_index <= mp_macro_text)
# define file_state      (mp_input_index >  mp_macro_text)
# define parameter_start mp_input_limit


# define MP_VOID             (mp_node) (1)
# define MP_PROGRESSION_FLAG (mp_node) (2)


# define cur_exp_value_number  mp->cur_exp.data.n
# define cur_exp_value_boolean mp_number_to_int(mp->cur_exp.data.n)
# define cur_exp_node          mp->cur_exp.data.node
# define cur_exp_str           mp->cur_exp.data.str
# define cur_exp_knot          mp->cur_exp.data.p
# define cur_exp_type          mp->cur_exp.type


# define mp_min_tension mp_three_quarter_unit_t


# define mp_bezier_error (720*(256*256*16)) + 1

# define mp_floor(a)  ((a) >= 0 ? (int) (a) : -(int) (-(a)))
# define mp_sign(v)   ((v) > 0 ? 1 : ((v) < 0 ? -1 : 0 ))
# define mp_out(A)    (double)((A)/16)

# define p_nextnext mp_next_knot(mp_next_knot(p))
# define p_next     mp_next_knot(p)

/*tex  MOVE

The first argument to |try_eq| is the location of a value node in a capsule that will soon be
recycled. The second argument is either a location within a pair or transform node pointed to by
|cur_exp|, or it is |NULL| (which means that |cur_exp| itself serves as the second argument). The
idea is to leave |cur_exp| unchanged, but to equate the two operands.

*/

# define mp_equation_threshold_t mp->math->md_equation_threshold_t


# define make_cp_a_colored_object(cp,p) do { \
    cp = p; \
    while (cp != NULL) { \
        if (mp_has_color(cp)) { \
            break; \
        } else { \
            cp = cp->link; \
        } \
    } \
} while (0)

# define set_color_val(A,B) do { \
    if (mp_number_negative(A)) { \
        mp_set_number_to_zero(A); \
    } else if (mp_number_greater(A,mp_unity_t)) { \
        mp_set_number_to_unity(A); \
    } else { \
        mp_number_clone(A, (B)); \
    } \
} while (0) \

/*tex  MOVE

The |everyjob| command simply assigns a nonzero value to the global variable |every_job_sym|.

*/


# define mp_max_integer 0x7FFFFFFF



# define graphic_next_knot(A)      (A)->next
# define graphic_originator(A)     (A)->originator
# define graphic_type(A)           (A)->type
# define graphic_link(A)           (A)->next
# define graphic_color_model(A)    (A)->color_model
# define graphic_red_val(A)        (A)->color.red
# define graphic_green_val(A)      (A)->color.green
# define graphic_blue_val(A)       (A)->color.blue
# define graphic_cyan_val(A)       (A)->color.cyan
# define graphic_magenta_val(A)    (A)->color.magenta
# define graphic_yellow_val(A)     (A)->color.yellow
# define graphic_black_val(A)      (A)->color.black
# define graphic_grey_val(A)       (A)->color.gray
# define graphic_path_ptr(A)       (A)->path
# define graphic_htap_ptr(A)       (A)->htap
# define graphic_pen_ptr(A)        (A)->pen
# define graphic_linejoin_val(A)   (A)->linejoin
# define graphic_linecap_val(A)    (A)->linecap
# define graphic_stacking_val(A)   (A)->stacking
# define graphic_bytemap_val(A)    (A)->bytemap
# define graphic_bytemap_nx_val(A) (A)->bytemapnx
# define graphic_bytemap_ny_val(A) (A)->bytemapny
# define graphic_bytemap_nz_val(A) (A)->bytemapnz
# define graphic_maskmap_val(A)    (A)->maskmap
# define graphic_maskmap_nx_val(A) (A)->maskmapnx
# define graphic_maskmap_ny_val(A) (A)->maskmapny
# define graphic_maskmap_nz_val(A) (A)->maskmapnz
# define graphic_miterlimit_val(A) (A)->miterlimit
# define graphic_curvature_val(A)  (A)->curvature
# define graphic_accuracy_val(A)   (A)->accuracy
# define graphic_mesh_val(A)       (A)->mesh
# define graphic_pre_script(A)     (A)->pre_script
# define graphic_post_script(A)    (A)->post_script
# define graphic_pre_length(A)     (A)->pre_length
# define graphic_post_length(A)    (A)->post_length
# define graphic_dash_ptr(A)       (A)->dash

# define mp_graphic_export_color(q,p) \
if (mp_color_model(p) == mp_uninitialized_model) { \
    graphic_color_model(q) = (unsigned char) (mp_number_to_scaled(internal_value(mp_default_color_model_internal))/65536); \
    graphic_cyan_val(q)    = 0; \
    graphic_magenta_val(q) = 0; \
    graphic_yellow_val(q)  = 0; \
    graphic_black_val(q)   = graphic_color_model(q) == mp_cmyk_model ? (mp_number_to_scaled(mp_unity_t)/65536.0) : 0; \
} else { \
    graphic_color_model(q) = (unsigned char) mp_color_model(p); \
    graphic_cyan_val(q)    = mp_number_to_double(p->cyan); \
    graphic_magenta_val(q) = mp_number_to_double(p->magenta); \
    graphic_yellow_val(q)  = mp_number_to_double(p->yellow); \
    graphic_black_val(q)   = mp_number_to_double(p->black); \
}

# define mp_graphic_export_scripts(q,p) \
if (mp_pre_script (p)) { \
    graphic_pre_script(q) = mp_strndup((const char *) mp_pre_script(p)->str, mp_pre_script(p)->len); \
    graphic_pre_length(q) = mp_pre_script(p)->len; \
} \
if (mp_post_script(p)) { \
    graphic_post_script(q) = mp_strndup((const char *) mp_post_script(p)->str, mp_post_script(p)->len); \
    graphic_post_length(q) = mp_post_script(p)->len; \
}

/*tex Declarations, most can go but we will split in modules anyway so ... */


char               *mp_run_script                  (MP mp, const char *str, size_t len, int n);
void                mp_run_internal                (MP mp, int action, int n, int type, const char *iname);
void                mp_run_logger                  (MP mp, int target, const char *s, size_t l);
int                 mp_run_overload                (MP mp, int property, const char *, int);
void                mp_run_error                   (MP mp, const char *, const char *, int);
void                mp_run_warning                 (MP mp, const char *);
void                mp_run_status                  (MP mp);

char               *mp_make_text                   (MP mp, const char *str, size_t len, int mode);

/*tex

    These print functions are the main ones. We try to use the format variant when possible,
    although, unlike in \TEX\ we don't save much but that might change as we add more tracing
    options. It's a stepwise process to introduce this.

*/

void                mp_print_char                  (MP mp, unsigned char k);
void                mp_print_string                (MP mp, const char *s);
void                mp_print_flush_line            (MP mp);
void                mp_print_format                (MP mp, const char *format, ...);

void                mp_begin_diagnostic            (MP mp);
void                mp_begin_diagnostic_print      (MP mp, const char *s, const char *t, int nuline);
void                mp_end_diagnostic              (MP mp, int blank_line);

void                mp_print_path                  (MP mp, mp_knot h, const char *s, int nuline); // diagnostic
void                mp_print_pen                   (MP mp, mp_knot h, const char *s, int nuline); // diagnostic
void                mp_print_edges                 (MP mp, mp_node h, const char *s, int nuline); // diagnostic

# define            mp_print_number(mp,n)          mp->math->md_print(mp,&(n))

void                mp_print_nl                    (MP mp, const char *s);
void                mp_print_ln                    (MP mp);
void                mp_print_mp_string             (MP mp, mp_string s);
void                mp_print_type                  (MP mp, int t);
void                mp_print_capsule               (MP mp, mp_node p);
void                mp_print_variable_name         (MP mp, mp_node p);
void                mp_print_exp                   (MP mp, mp_node p, int verbosity);

void                mp_print_path_only             (MP mp, mp_knot h);

void                mp_print_cmd_mod               (MP mp, int c, int m);
void                mp_print_dependency            (MP mp, mp_value_node p, int t);

/* */

void                mp_show_token_list             (MP mp, mp_node p, mp_node q);
void                mp_show_token_list_space       (MP mp, mp_node p, mp_node q);

void                mp_get_next                    (MP mp);

/* void             mp_free_node                   (MP mp, mp_node p, size_t siz); */
void                mp_free_symbolic_node          (MP mp, mp_node p);
void                mp_free_dash_node              (MP mp, mp_dash_node p);
void                mp_free_value_node             (MP mp, mp_node p);
void                mp_free_token_node             (MP mp, mp_node p);

void                mp_flush_token_list            (MP mp, mp_node p);

int                 mp_compare_symbols_entry       (void *p, const void *pa, const void *pb);
mp_symbol           mp_new_symbols_entry           (MP mp, unsigned char *nam, size_t len);
void                mp_free_symbol_node            (MP mp, mp_symbol p);

void                mp_fix_date_and_time           (MP mp);

/*tex
    Testing with as static mp_number actually gives a good idea where these numbers can get adapted
    when passed around. Sometimes it happens as side effect so we might look intio that one day.
*/

void                mp_do_set_value_sym            (MP mp, mp_token_node A, mp_symbol B);
void                mp_do_set_value_number         (MP mp, mp_token_node A, const mp_number *B);
void                mp_do_set_value_str            (MP mp, mp_token_node A, mp_string B);
void                mp_do_set_value_node           (MP mp, mp_token_node A, mp_node B);
void                mp_do_set_value_knot           (MP mp, mp_token_node A, mp_knot B);
mp_node             mp_do_get_subscr_head          (MP mp, mp_value_node A);
mp_node             mp_do_get_attribute_head       (MP mp, mp_value_node A);

mp_node             mp_new_value_node              (MP mp);
void                mp_flush_cur_exp               (MP mp, mp_value v);
mp_knot             mp_aux_new_knot                    (MP mp);
void                mp_free_knot_list              (MP mp, mp_knot p);
void                mp_free_knot                   (MP mp, mp_knot p);
void                mp_reallocate_paths            (MP mp, int l);
void                mp_reduce_angle                (MP mp, mp_number *a);
mp_knot             mp_convex_hull                 (MP mp, mp_knot h);
void                mp_simplify_path               (MP mp, mp_knot h);
void                mp_sqrt_det                    (MP mp, mp_number *ret, const mp_number *a_orig, const mp_number *b_orig, const mp_number *c_orig, const mp_number *d_orig);
void                mp_flush_dash_list             (MP mp, mp_edge_header_node h);
void                mp_free_edges                  (MP mp, mp_edge_header_node h);
mp_edge_header_node mp_copy_objects                (MP mp, mp_node p, mp_node q);
void                mp_dash_offset                 (MP mp, mp_number *x, mp_dash_node h);
void                mp_set_bbox                    (MP mp, mp_edge_header_node h, int top_level);
mp_knot             mp_insert_knot                 (MP mp, mp_knot q, mp_number *x, mp_number *y);
void                mp_new_dep                     (MP mp, mp_node q, mp_variable_type newtype, mp_value_node p, int where);
void                mp_new_indep                   (MP mp, mp_node p, int where);
void                do_set_dep_value               (MP mp, mp_value_node p, mp_number *q);
void                mp_free_dep_node               (MP mp, mp_value_node p, int where);
mp_value_node       mp_p_plus_fq                   (MP mp, mp_value_node p, mp_number *f, mp_value_node q, mp_variable_type t, mp_variable_type tt);
mp_value_node       mp_p_over_v                    (MP mp, mp_value_node p, mp_number *v, int t0, int t1);
void                mp_make_known                  (MP mp, mp_value_node p, mp_value_node q);
void                mp_fix_dependencies            (MP mp);
void                mp_ring_delete                 (MP mp, mp_node p);
void                mp_exclaim_redundant_equation  (MP mp);
const char         *mp_cmd_mod_string              (MP mp, int c, int m);
void                mp_reallocate_input_stack      (MP mp, int newsize);
int                 mp_true_line                   (MP mp);
void                mp_back_input                  (MP mp);
void                mp_back_error                  (MP mp, const char *msg, const char *hlp) ;
void                mp_formatted_error             (MP mp, const char *hlp, const char *fmt, ...);
void                mp_formatted_back_error        (MP mp, const char *hlp, const char *fmt, ...);
void                mp_formatted_warn              (MP mp, const char *fmt, ...);
void                mp_formatted_fatal_error       (MP mp, const char *fmt, ...);
void                mp_firm_up_the_line            (MP mp);

void                mp_flush_token_pool            (MP mp);
void                mp_flush_pair_pool             (MP mp);
void                mp_flush_color_pool            (MP mp);
void                mp_flush_transform_pool        (MP mp);
void                mp_flush_dash_pool             (MP mp);
void                mp_flush_shape_pool            (MP mp);
void                mp_flush_knot_pool             (MP mp);
void                mp_flush_start_pool            (MP mp);
void                mp_flush_stop_pool             (MP mp);
void                mp_flush_value_pool            (MP mp);
void                mp_flush_save_pool             (MP mp);
void                mp_flush_if_pool               (MP mp);
void                mp_flush_loop_pool             (MP mp);
void                mp_flush_subst_pool            (MP mp);
void                mp_flush_edge_header_pool      (MP mp);
void                mp_flush_knot_object_pool      (MP mp);
void                mp_flush_shape_object_pool     (MP mp);
void                mp_flush_start_object_pool     (MP mp);
void                mp_flush_stop_object_pool      (MP mp);

void                mp_scan_primary                (MP mp);
void                mp_scan_secondary              (MP mp);
void                mp_scan_tertiary               (MP mp);
void                mp_scan_expression             (MP mp);
void                mp_scan_suffix                 (MP mp);


void                mp_stop_iteration              (MP mp);
void                mp_check_script_result         (MP mp, char *s);
void                mp_get_x_next                  (MP mp);
void                mp_macro_call                  (MP mp, mp_node def_ref, mp_node arg_list, mp_symbol macro_name);

void                mp_set_cur_exp_knot            (MP mp, mp_knot n);
void                mp_set_cur_exp_node            (MP mp, mp_node n);
void                mp_set_cur_exp_value_boolean   (MP mp, int b);
void                mp_set_cur_exp_value_number    (MP mp, mp_number *n);
void                mp_set_cur_exp_str             (MP mp, mp_string s);

mp_node             mp_stash_cur_exp               (MP mp);
void                mp_unstash_cur_exp             (MP mp, mp_node p);
void                mp_display_error               (MP mp, mp_node p);
void                mp_recycle_value               (MP mp, mp_node p);
void                mp_known_pair                  (MP mp);
void                mp_do_boolean_error            (MP mp);
mp_knot             mp_simple_int_knot             (MP mp, int x, int y);

/*tex declare action procedures for use by |do_statement| */

void                mp_do_show_whatever            (MP mp);
void                mp_do_bounds                   (MP mp);
void                mp_do_add_to                   (MP mp);

/*tex declare the output procedures */

void                mp_do_ship_out                 (MP mp);
void                mp_do_message                  (MP mp);
void                mp_do_write                    (MP mp);

/*tex declare the procedure called |make_eq| */

mp_node             mp_scan_declared_variable      (MP mp);
void                mp_check_delimiter             (MP mp, mp_symbol l_delim, mp_symbol r_delim);
void                mp_do_new_internal             (MP mp);

void                mp_bytemap_new                 (MP mp);
void                mp_bytemap_copy                (MP mp);
void                mp_bytemap_reset               (MP mp);
void                mp_bytemap_set_options         (MP mp);
void                mp_bytemap_clip                (MP mp);
void                mp_bytemap_value               (MP mp, mp_node p, int c);
int                 mp_bytemap_valid_data          (MP mp, int index);
int                 mp_aux_weighted                (int r, int g, int b);
/* void             mp_clear_color                 (MP mp, void *n); */

void                mp_close_files                 (MP mp);
void                mp_close_files_and_terminate   (MP mp);
void                mp_final_cleanup               (MP mp);


/* todo: as in tex, use %h for last help */

/*tex All macros from the former mp.c (identical redefinitions in the mp* files are benign). */











































































# define mp_get_sym_info(A)   mp_get_indep_value(A)
# define mp_set_sym_info(A,B) mp_set_indep_value(A, (B))
# define mp_get_sym_sym(A)    (A)->data.sym
# define mp_set_sym_sym(A,B)  (A)->data.sym = (mp_symbol)(B)

# define eq_text(A)     (A)->text
# define eq_type(A)     (A)->type
# define eq_property(A) (A)->property
# define eq_valent(A)   (A)->v.data.indep.equivalent
# define eq_node(A)     (A)->v.data.node
# define eq_symbol(A)   (mp_symbol) (A)->v.data.node

# define mp_get_value_sym(A)    ((mp_token_node) (A))->data.sym
# define mp_get_value_number(A) ((mp_token_node) (A))->data.n
# define mp_get_value_node(A)   ((mp_token_node) (A))->data.node
# define mp_get_value_str(A)    ((mp_token_node) (A))->data.str
# define mp_get_value_knot(A)   ((mp_token_node) (A))->data.p

# define mp_get_hashloc(A)   ((mp_value_node)(A))->hashloc
# define mp_set_hashloc(A,B) ((mp_value_node)(A))->hashloc = B

# define mp_get_parent(A)    ((mp_value_node)(A))->parent
# define mp_set_parent(A,B)  ((mp_value_node)(A))->parent = B

# define TOO_LARGE(a) (fabs((a)) > 4096.0)

# define PI           3.1415926535897932384626433832795028841971

# define max_bytemaps 1024

# define mp_set_double_value(mp,target,what) \
if (what->type == mp_known_type) { \
    *target = mp_number_to_double(mp_get_value_number(what)); \
}


/*tex Unit declarations. */

# include "mpprint.h"
# include "mpnodes.h"
# include "mppath.h"
# include "mpsolve.h"
# include "mparithmetic.h"
# include "mpinput.h"
# include "mpexpressions.h"
# include "mpstatements.h"
# include "mpbytemap.h"
# include "mpexport.h"
# include "mpshipout.h"

/*tex 
    Shared declarations: string pool and other plugin entry points and public helpers used across 
    units.
*/

extern void         mp_add_string_reference    (MP mp, mp_string s);
extern void         mp_append_char             (MP mp, unsigned char c);
extern void         mp_append_str              (MP mp, const char *s, int len);
extern void       * mp_aux_copy_strings_entry  (const void *p);
extern mp_string    mp_concat_strings          (MP mp, mp_string a, mp_string b);
extern mp_string    mp_chop_string             (MP mp, mp_string s, int a, int b);
extern void         mp_delete_string_reference (MP mp, mp_string s);
extern void         mp_flush_string            (MP mp, mp_string s);
extern void         mp_free_strings            (MP mp);
extern MP           mp_initialize              (MP_options *opt);
extern void         mp_initialize_strings      (MP mp);
extern mp_string    mp_intern                  (MP mp, const char *s);
extern MP           mp_new_instance            (void);
extern MP_options * mp_options                 (void);
extern void         mp_reset_cur_string        (MP mp);
extern mp_string    mp_return_string           (MP mp, const char *s);
extern void         mp_str_room                (MP mp, int wsize);
extern int          mp_str_vs_str              (MP mp, mp_string s, mp_string t);
extern char       * mp_strdup                  (const char *s);
extern char       * mp_strndup                 (const char *p, size_t l);

# endif
