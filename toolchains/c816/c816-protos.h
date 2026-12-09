#ifdef TREE_CODE
extern void c816_pr_interrupt (struct cpp_reader *pfile ATTRIBUTE_UNUSED);
extern void c816_pr_output (struct cpp_reader *pfile ATTRIBUTE_UNUSED);
extern void c816_output_aligned_decl_local (FILE *, tree, char *, unsigned HOST_WIDE_INT, unsigned HOST_WIDE_INT);
#endif

extern void override_options (void);
extern void c816_cond_reg_usage (void);
extern void c816_opt_options (int, int);
extern int cool_sa_size (void);
extern void cool_output_function_prologue (FILE *, HOST_WIDE_INT ATTRIBUTE_UNUSED);
extern void cool_output_function_epilogue (FILE *, HOST_WIDE_INT ATTRIBUTE_UNUSED);
extern void asm_output_ascii (FILE *, unsigned char *, int);

#if defined RTX_CODE
extern rtx function_arg (int cum, enum machine_mode mode, tree type, int named);
extern rtx gen_rtx (enum rtx_code, enum machine_mode, ...);
extern int cool_const_address_p (rtx, int, rtx);
extern int cool_address_cost (rtx, unsigned char);
extern int page0_mem (rtx);
extern void notice_update_cc (rtx, rtx);
extern void c816_prescan_insn (rtx, rtx *, int);
extern void print_operand (FILE *, rtx, int);
extern void print_operand_address (FILE *, rtx);
extern bool expand_a_shift (enum machine_mode, int, rtx[]);

extern const char *output_add_wide (rtx insn, rtx *operands);
extern const char *output_sub_wide (rtx insn, rtx *operands);
extern const char *output_branch (rtx insn, rtx *operands, int reverse);
extern const char *output_commutative (rtx insn, rtx *operands);
extern const char *output_divmod (rtx insn, rtx *operands, int signedp);
extern const char *output_extend (rtx insn, rtx *operands, int signed_p);
extern const char *output_fneg (rtx insn, rtx *operands);
extern const char *output_left_shift (rtx insn, rtx *operands, int signedp);
extern const char *output_libcall (rtx insn, rtx *operands, int n_par_r, int n_par_s,
                                   int commutative, const char *_template,
                                   int fsub, int no_call, int alt_reg);
extern const char *output_logical (rtx insn, rtx *operands);
extern const char *output_move (rtx insn, rtx *operands);
extern const char *output_movstr (rtx insn, rtx *operands);
extern const char *output_mult (rtx insn, rtx *operands, int signedp, unsigned int mask);
extern const char *output_not (rtx insn, rtx *operands);
extern const char *output_right_shift (rtx insn, rtx *operands, int signedp);
extern const char *output_to_float (rtx insn, rtx *operands, int uns, unsigned int mask);
extern const char *output_to_int (rtx insn, rtx *operands, int uns);
#endif
