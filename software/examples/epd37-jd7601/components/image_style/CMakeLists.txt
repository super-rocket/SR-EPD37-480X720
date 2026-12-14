idf_component_register(SRCS "image_style.c" "image_style_experimental.c" "image_style_low_noise.c"
                       INCLUDE_DIRS ".")
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -fno-fast-math -ffp-contract=off)
