prefix=/usr
exec_prefix=${prefix}
libdir=${prefix}/lib
includedir=${prefix}/include

Name: egl
Description: Mali EGL 1.5 library
Version: 1.5
Libs: -L${libdir} -lEGL
Libs.private: -lm -lpthread
Cflags: -I${includedir}
