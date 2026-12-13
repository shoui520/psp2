enable_language(CXX)
# SceNpCommerce2 (vs0:sys/external/np_commerce2.suprx), built by Sony with SNC 3.57. No debug
# record names its files: they are split where its parts are (ours).
psp2_module(vs0_sys_external_np_commerce2 KIND user COMPILER snc SOURCES
	commerce2.c
	library.c
	empty_store_check.c
	store_icon.c
	context.c
	input_check.c
	ipc.c
	result.c
	price.c
	price_check.c
	shell_requests.c
	create_request.c
	object_table.c
	start_request.c
	request_table.c
	settings.c
	shell_events.c
	shell_slot.c
	tlv.c
	response.c
	category.c
	product.c
	entry.c
	sku.c
	reward.c
	thunks.c
	texts.c
	package.c
	request.c
	http.c
	sender.c
	${PSP2_SRC}/vsh/lowlayer/src/shell_svc/weak_call.cpp
)
