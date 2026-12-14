psp2_module(vs0_vsh_common_libmarlindownloader KIND user COMPILER snc SOURCES
	${CMAKE_SOURCE_DIR}/vsh/app/common/src/libmarlin/downloader/mlndl_api.c
	${CMAKE_SOURCE_DIR}/vsh/app/common/src/libmarlin/downloader/mlndl_engine.c
	${CMAKE_SOURCE_DIR}/vsh/app/common/src/libmarlin/downloader/mlndl_http.c
	${CMAKE_SOURCE_DIR}/vsh/app/common/src/libmarlin/downloader/mlndl_protocol.c
	${CMAKE_SOURCE_DIR}/vsh/app/common/src/libmarlin/downloader/mlndl_np.c
	mlndl_vsh_net.c
	${CMAKE_SOURCE_DIR}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${CMAKE_SOURCE_DIR}/sys/sdk/target/src/libsnc/unwind_pr1.c
)
target_compile_definitions(vs0_vsh_common_libmarlindownloader PRIVATE MLNDL_VSH)
target_include_directories(vs0_vsh_common_libmarlindownloader PRIVATE
	${CMAKE_SOURCE_DIR}/vsh/app/common/src/libmarlin/downloader
)
