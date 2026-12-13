# SceBEAVCorePlayer (vs0:vsh/common/libBEAVCorePlayer.suprx), built by Sony with SNC 3.57 in C++:
# the BECore media player behind the video and music players (HLS live streams, MP4/TS/MP3/AAC
# sources, demuxers, decoders and the AV sync). Global new/delete, memcpy/memset and the
# pure-virtual handler come from ScePafStdc.
enable_language(CXX)
set(MODULE_IMPORT_NAMES
	vsh/paf/fw/3.650.011-CEX.exports.yml
)
psp2_module(vs0_vsh_common_libBEAVCorePlayer KIND user COMPILER snc SOURCES
	libBEAVCorePlayer.cpp
	be_log.cpp
	be_os.cpp
	be_mem.cpp
	be_kind.cpp
	be_component.cpp
	be_mport_property.cpp
	be_property.cpp
	be_ringbuf_property.cpp
	be_aubuf_property.cpp
	be_aframebuf_property.cpp
	be_vframebuf_property.cpp
	be_avsync.cpp
	be_avsrc_property.cpp
	be_avcdec.cpp
	be_avcdec_property.cpp
	be_mp3dec.cpp
	be_mp3_unmapmem_property.cpp
	be_ringbuf.cpp
	ls_util.cpp
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64mod.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64shr.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i32ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr0.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr1.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/unwind_pr2.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/aeabi_div0.c
	${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c
	${PSP2_SRC}/sys/sdk/target/src/aes/aes.S
)
# the SDK's AES library (built with GCC 4.8 and GNU AS): the HLS segment decryption
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48
	COMPILE_OPTIONS "-fno-stack-protector;-fno-toplevel-reorder")
# libSceAes as Sony built it: GCC -O3 with loop prefetching and no memcpy loop distribution.
set_property(SOURCE ${PSP2_SRC}/sys/sdk/target/src/aes/libaes.c APPEND PROPERTY COMPILE_OPTIONS
	-O3 -fprefetch-loop-arrays -fno-tree-loop-distribute-patterns)
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/aes/aes.S
	PROPERTIES COMPILE_DEFINITIONS PSP2_COMPILER_GCC48)
# this libsnc's 64-bit helpers carry stack guards
set_source_files_properties(${PSP2_SRC}/sys/sdk/target/src/libsnc/i64ops.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64mod.c
	${PSP2_SRC}/sys/sdk/target/src/libsnc/i64shr.c
	PROPERTIES COMPILE_OPTIONS -Xssp=all)

# the stream library's plugins, SimpleVITAHttp and the player's HTTP stream
target_sources(vs0_vsh_common_libBEAVCorePlayer PRIVATE
	ls_aes_plugin.cpp
	ls_os_plugin.cpp
	ls_http_plugin.cpp
	simple_vita_http.cpp
	ls_globals.cpp
	ls_demux.cpp
	ls_keycache.cpp
	ls_init.cpp
	ls_mem.cpp
	ls_os.cpp
	ls_wait.cpp
	ls_io.cpp
	ls_buffer.cpp
	ls_cache.cpp
	ls_m3u8.cpp
	ls_segment.cpp
	ls_session.cpp
	ls_stream.cpp
	ls_transfer.cpp
	ls_variant.cpp
	ls_session_loop.cpp
	ls_packed_audio.cpp
	be_http_stream.cpp
	be_stream.cpp
)
# Sony's thread exit goes through SceThreadmgrCoredumpTime's export of sceKernelExitThread
set_source_files_properties(ls_os_plugin.cpp PROPERTIES
	COMPILE_DEFINITIONS "sceKernelExitThread=SceThreadmgrCoredumpTime_sceKernelExitThread")

# the player's SceBemp2sys wrappers and the components after them (0x81032998..0x81050000)
target_sources(vs0_vsh_common_libBEAVCorePlayer PRIVATE
	be_stream_info.cpp
	be_ac3_parser.cpp
	be_eac3_parser.cpp
	be_mpeg_video_parser.cpp
	be_mp3_parser.cpp
	be_message.cpp
	be_auman_property.cpp
	be_cc_component.cpp
	be_cc_property.cpp
	be_aacdec_port.cpp
	be_aacdec_property.cpp
	be_dec_property.cpp
	be_avcdec_port.cpp
	be_mp3dec_port.cpp
	be_mp3dec_property.cpp
	be_au_ticket.cpp
	be_aacdec.cpp
	be_aac_unmapmem_property.cpp
	be_tsdec.cpp
	be_tsdec_property.cpp
	be_istreamsrc.cpp
	be_aac_parser.cpp
	be_parser_registry.cpp
	be_avc_parser.cpp
	be_aubuf.cpp
	be_aframebuf.cpp
	be_vframebuf.cpp
	be_stream_kind.cpp
	be_plugin.cpp
	be_auman.cpp
	be_component_info.cpp
	be_object_manager.cpp
	be_component_desc.cpp
)
# the ticket table's constructor and destructor variants carry their own copies of the body
set_source_files_properties(be_au_ticket.cpp PROPERTIES
	COMPILE_OPTIONS "-Xinlinesize=200;-Xautoinlinesize=100")
# built at -O3: its block layout (one block per return statement, failure paths kept in line)
# and its larger inlining limits show in the registries, which inline their hash map's
# destructor, in the components' and ports' constructor and destructor variants, which carry
# their own copies of the body, and in the property set and the closed-caption data queue
set_source_files_properties(be_component.cpp be_stream_kind.cpp be_component_info.cpp
	be_object_manager.cpp be_component_desc.cpp be_plugin.cpp be_cc_component.cpp be_auman.cpp
	be_property.cpp be_cc_data_queue.cpp be_aacdec_port.cpp be_aacdec.cpp
	be_mp3dec_port.cpp be_mp3dec.cpp be_ringbuf.cpp be_mpeg_video_parser.cpp be_stream.cpp be_avcdec_port.cpp be_avcdec.cpp
	be_isobmfdec.cpp be_isobmfdec_sample.cpp be_component_factory.cpp be_avsync.cpp be_ts_index.cpp be_tsdec.cpp
	be_istreamsrc.cpp be_parser_registry.cpp be_avc_parser.cpp be_aubuf.cpp be_aframebuf.cpp be_vframebuf.cpp
	be_au_engine.cpp be_mp4_engine.cpp be_ts_engine.cpp
	PROPERTIES
	COMPILE_OPTIONS -O3)
# the transport stream index streams' destructor variants carry their own copies of the body
set_source_files_properties(be_tsidx_adapter.cpp be_tsidx_stream.cpp PROPERTIES
	COMPILE_OPTIONS "-O3;-Xautoinlinesize=50")

# the components at 0x81070000..0x81090000: events, the closed-caption data queue, player
# parameters and buffer allocators
target_sources(vs0_vsh_common_libBEAVCorePlayer PRIVATE
	be_event.cpp
	be_payload.cpp
	be_isobmfdec.cpp
	be_cc_data_buffer.cpp
	be_avc_property.cpp
	be_cc_data_queue.cpp
	be_isobmfdec_property.cpp
	be_path.cpp
	be_au_engine.cpp
	be_param.cpp
	be_isobmfdec_sample.cpp
	be_mp4_engine.cpp
)
# the payload's destructor variants carry their own copies of its body
set_source_files_properties(be_payload.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=50)

# the player and its streams at 0x81000000..0x8100f6f4
target_sources(vs0_vsh_common_libBEAVCorePlayer PRIVATE
	be_ls_stream.cpp
	be_core_player.cpp
	be_player_commands.cpp
	be_player.cpp
	be_passthrough.cpp
	be_stream_player.cpp
	be_passthrough_property.cpp
	be_pgdn_mp4_stream.cpp
)
set_source_files_properties(be_core_player.cpp be_pgdn_mp4_stream.cpp be_isobmfdec.cpp be_tsidx_adapter.cpp PROPERTIES
	COMPILE_DEFINITIONS "sceKernelExitThread=SceThreadmgrCoredumpTime_sceKernelExitThread")

# the components at 0x81090000..0x810b0000: the MP4 tracks' codec configurations
target_sources(vs0_vsh_common_libBEAVCorePlayer PRIVATE
	be_avc_config.cpp
	be_aac_config.cpp
	be_component_factory.cpp
	be_tsidx_adapter.cpp
	be_tsidx_stream.cpp
	be_ts_engine.cpp
	be_isobmf.cpp
	be_isobmf_track.cpp
	be_sequence_mark.cpp
	be_ts_index.cpp
	be_list.cpp
	be_file.cpp
	be_ts_demuxer.cpp
)
# the parameter set readers inline their length lookups
set_source_files_properties(be_avc_config.cpp be_isobmf_track.cpp PROPERTIES
	COMPILE_OPTIONS -Xautoinlinesize=50)
