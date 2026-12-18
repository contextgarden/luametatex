/*
    See license.txt in the root of this project.
*/

# ifndef LMT_MPBYTEMAP_H
# define LMT_MPBYTEMAP_H

extern int    mp_aux_bytemap_get_byte (MP mp, bytemap_data *bytemap, mp_number *source);
extern void   mp_aux_reset_bytemap    (MP mp, int index);
extern void   mp_aux_reset_bytemaps   (MP mp);
extern void   mp_bytemap_bounds       (MP mp, mp_node p, int c, int clip);
extern void   mp_bytemap_found        (MP mp, mp_node p, int c);
extern char  *mp_bytemap_get_value    (MP mp, int index, int *nx, int *ny, int *nz);
extern int    mp_bytemap_grow         (MP mp);
extern void   mp_bytemap_path         (MP mp, mp_node p, int c);
extern void   mp_bytemap_reduce       (MP mp);
extern void   mp_bytemap_reset_all    (MP mp);
extern void   mp_bytemap_set          (MP mp);
extern void   mp_bytemap_set_byte     (MP mp);
extern void   mp_bytemap_set_offset   (MP mp);

# endif
