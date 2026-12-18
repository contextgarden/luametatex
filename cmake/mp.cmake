# The MetaPost library: the themed units in source/mp/ (shared header
# mpinternal.h; the original monolithic documentation is kept in the
# comment-only mpdoc.c, which is not compiled). The string and number
# plugins (mpstrings.c, mpmath*.c) live in source/mp/ as well.
set(mp_sources
    source/mp/mpprint.c
    source/mp/mpnodes.c
    source/mp/mppath.c
    source/mp/mpsolve.c
    source/mp/mparithmetic.c
    source/mp/mpinput.c
    source/mp/mpexpressions.c
    source/mp/mpstatements.c
    source/mp/mpshipout.c
    source/mp/mpbytemap.c
    source/mp/mpexport.c
)
list(APPEND mp_sources

    source/mp/mpstrings.c
    source/mp/mpmathscaled.c
    source/mp/mpmathdouble.c
    source/mp/mpmathbinary.c
    source/mp/mpmathdecimal.c
    source/mp/mpmathposit.c
    source/mp/mpmathinterval.c

    source/libraries/decnumber/decContext.c
    source/libraries/decnumber/decNumber.c

    source/libraries/avl/avl.c

    source/lua/lmtmplib.c
)

add_library(mp STATIC ${mp_sources})

# Ensure target dependencies for circular symbol resolution
target_link_libraries(mp PRIVATE utilities luarest lua)

target_include_directories(mp PRIVATE
    .
    source/.
    source/mp
    source/luacore/lua55/src
    source/libraries/avl
    source/libraries/decnumber
    source/utilities
    source/libraries/mimalloc/include
    source/libraries/softposit/source/include
    source/libraries/filib
)

target_compile_definitions(mp PUBLIC
    DECUSE64=1
  # DECCHECK=1
  # DECBUFFER=512
    DECNUMDIGITS=1000
)

# Floating-point precision rules for MetaPost path solving
if (MSVC)
    target_compile_options(mp PRIVATE
     #  /O2 /Oi /Ot
        /fp:precise
    )
else()
    target_compile_options(mp PRIVATE
        -O3
        -fno-fast-math
        -ffp-contract=off
        -fno-associative-math
        -fno-strict-aliasing
        -Wno-unused-parameter
        -Wno-sign-compare
        -Wno-cast-qual
        -Wno-cast-align
    )
endif()

if (CMAKE_C_COMPILER_ID STREQUAL "Clang")
    target_compile_options(mp PRIVATE
        -Wno-unreachable-code-break
    )
endif()
