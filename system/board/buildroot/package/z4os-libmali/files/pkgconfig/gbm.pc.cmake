prefix=/usr
exec_prefix=${prefix}
libdir=${prefix}/lib
includedir=${prefix}/include

Name: gbm
Description: Mali GBM library
Version: 23.3.0
Libs: -L${libdir} -lgbm
Libs.private: -lm -lpthread
Cflags: -I${includedir}
