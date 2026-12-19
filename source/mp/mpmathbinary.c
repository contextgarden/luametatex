/*
    See license.txt in the root of this project.
*/

# include "mpmathbinary.h"

/*tex 
    We don't support the binary number format because no one uses it. We kept decimal 
    because it can also be handy at the \TEX\ end. 
*/

extern void tex_normal_warning (const char *t, const char *p);

math_data *mp_initialize_binary_math(MP mp)
{
    (void) (mp);
    tex_normal_warning("lua:mp", "binary mode is not available");
    return NULL;
}
