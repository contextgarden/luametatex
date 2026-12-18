/*
    See license.txt in the root of this project.
*/

# ifndef LMT_MPEXPORT_H
# define LMT_MPEXPORT_H

extern mp_edge_header_node mp_find_edges_var         (MP mp, mp_node t);
extern void                mp_flush_dash_object_pool (MP mp);
extern void                mp_flush_edge_object_pool (MP mp);
extern mp_edge_object_node mp_graphic_export         (MP mp, mp_edge_header_node h);
extern void                mp_graphic_free_object    (MP mp, mp_graphic_object_node p);

# endif
