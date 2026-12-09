/* crtn.o: where _init() and _fini() end (see crti.c) */

__asm__(
"	.section .init, \"ax\", %progbits\n"
"	ldmea	fp, {fp, sp, pc}\n"
"	.previous");

__asm__(
"	.section .fini, \"ax\", %progbits\n"
"	ldmea	fp, {fp, sp, pc}\n"
"	.previous");
