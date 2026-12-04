#!/bin/bash
# The project's GCC 4.8 (C and C++ for arm-none-eabi, on Linux; see common.sh): CodeSourcery's
# GCC 4.8.3 20140320 (Sourcery CodeBench Lite 2014.05-28), the base of Sony's compiler, with
# the changes toward Sony's that the firmware's code shows.
#
# Sony's compiler names itself "4.8.3 20140320 (SCEI rev. 5.3.3)", and its libgcc was built
# in Sony's tree under sys/binary/current/psp2-gcc/src/release/arm-csl-2014q1-scei-5.3.3
# (the SDK libraries' DWARF): a CodeSourcery GCC with Sony's changes. 4.8.3 20140320 is
# this release's version and date. Mentor's download server is gone; the release's gcc
# tarball is kept in Fedora's lookaside cache (the arm-none-eabi-gcc-cs package, f20).
# Sony's changes include trunk work that Linaro 4.8 backported too: -fstack-protector-strong
# (strong-full.diff) and the backports of csl-backports.diff (see corrections()).
#
# configure tests the assembler's features (e.g. SHF_MERGE string sections), so the binutils
# go into the prefix first (build-binutils.sh); the driver then takes as and ld from there.
#
# usage: toolchains/build-binutils.sh && toolchains/build-csl.sh
#        (needs gmp, mpfr, mpc, flex, bison, texinfo, curl; installed with apt-get where it exists)
set -e
. "$(dirname "$0")/common.sh"
S=$R/toolchains
T=gcc-4.8-2014.05
A=gcc-2014.05-28.tar.bz2
URL=https://src.fedoraproject.org/repo/pkgs/arm-none-eabi-gcc-cs/$A/f17815dccade0fea6e37ebcc9aca6e2f/$A
SHA256=40a4a23215c77a0bb2032f8862f43b40a34d8ed261b6f6a551ce88c7a1a470c7
D=$TC/downloads/gcc-2014.05-28
P=${PREFIX:-$TC/csl-4.8-2014.05-strong$([ "$RAW" = 1 ] || echo -strd)}
W=$HOME/gcc48-csl                                 # build on the machine's own disk (fast)
AS=$P/bin/arm-none-eabi-as
LANGS=${LANGS:-c,c++}

if command -v apt-get >/dev/null && ! command -v flex >/dev/null; then
	sudo apt-get update -qq
	sudo DEBIAN_FRONTEND=noninteractive apt-get install -y -qq build-essential libgmp-dev \
		libmpfr-dev libmpc-dev flex bison texinfo curl >/dev/null
fi

# The corrections toward Sony's output that this base needs (RAW=1 leaves them out; each
# measured with match.py against the firmware). Two things Sony's code shows that Linaro 4.8
# changed are this release's own code: an untyped stack_tie (FSF 4.8) and a stored condition
# printed as one ite block.
corrections() {
	local A=gcc/config/arm
	# Trunk changes this release lacks and Sony's compiler has (csl-backports.diff, as Linaro
	# 4.8 backported them):
	# * the Thumb-2 LDRD/STRD peephole2s (r197530 and its helpers; this release has only the
	#   ldrd/strd insns), enabled here for every tune, not only those with prefer_ldrd_strd
	#   (Cortex-A15): Sony's kernel code pairs adjacent sp-relative word loads/stores into
	#   ldrd/strd (iofilemgr: 607 strd sp);
	# * lr used by the epilogue only once the epilogue exists (r198879, PR 42017): before that,
	#   lr is free for the allocator in a function that saves it anyway (sysmem
	#   ObjectHeapSetSizeClass: push {r4-r7, lr}, sub.w lr, r4, #0xc), and a copy of the return
	#   address ends lr's life early (sysmem MemBlockSetNameRaw: mov r6, lr after the push);
	# * ivopts lets an address use after the increment take the auto-increment (r202164), so a
	#   pointer stepped before its load becomes a pre-increment (iofilemgr vfs_is_full_path:
	#   ldrsb r3, [r0, #1]!);
	# * an add with carry into one of its low operands prints as the 16-bit adcs when the
	#   flags are dead (thumb2_reorg, r201411): rtc sceRtcTickAddMicroseconds adds a 64-bit
	#   tick with adds r2, r2, r4; adcs r3, r5;
	# * one DImode and/ior/xor insn each, with the core and the NEON alternatives (r197965,
	#   r199527, r199792, r199814, PR 56315; this release has NEON-only insns that disfavour
	#   core registers): Sony's code builds a 64-bit mask in core registers (acmgr
	#   SceSblACMgrForDriver_2E992B02: movt r1, #0xffff; and.w r5, r0, r1), not with vmov.i64.
	patch -p1 -s < $S/csl-backports.diff
	sed -i 's/&& current_tune->prefer_ldrd_strd/\&\& TARGET_THUMB2/' $A/ldrdstrd.md
	sed -i '/^(define_insn "\*thumb2_ldrd"$/,/^(include "ldmstm.md")$/s/&& current_tune->prefer_ldrd_strd/\&\& 1/' $A/arm.md
	# The ldm/stm insns (ldmstm.md) are recognized before *thumb2_ldrd/strd, so a pair of
	# stores to [rn] and [rn, #4] with ascending registers prints as stm, as in Sony's code
	# (threadmgr: 118 two-register stm sp, 6 such strd).
	sed -i -e '/^(include "ldmstm.md")$/d' \
		-e 's/^(define_insn "\*thumb2_ldrd"$/(include "ldmstm.md")\n\n(define_insn "*thumb2_ldrd"/' $A/arm.md
	# A single-register pop that returns prints as pop {pc} in Thumb-2 (16-bit), not
	# ldr pc, [sp], #4 (32-bit): Sony's kernel modules contain no ldr.w pc, [sp], #4 and use
	# pop {pc} after push {lr}. Both the RTL epilogue (arm.md "*ldr_with_return") and the
	# text return (arm.c output_return_instruction) are changed.
	perl -0pi -e 's/  "ldr%\?\\t%\|pc, \[%0\], #4"/  "*return TARGET_THUMB2 \&\& REGNO (operands[0]) == SP_REGNUM\n    ? \\"pop%?\\\\t{%|pc}\\" : \\"ldr%?\\\\t%|pc, [%0], #4\\";"/' $A/arm.md
	perl -0pi -e 's/sprintf \(instr, "ldr%s\\t%%\|%s, \[%%\|sp\], #4", conditional,/sprintf (instr, TARGET_THUMB2 ? "pop%s\\t{%%|%s}"\n\t\t\t\t     : "ldr%s\\t%%|%s, [%%|sp], #4", conditional,/' $A/arm.c
	grep -qF 'pop%?\\t{%|pc}' $A/arm.md && grep -qF 'pop%s\t{%%|%s}' $A/arm.c
	# A symbol plus a constant offset (&s[1], s + 0x4c) is loaded with a movw/movt pair, like
	# a bare symbol, not from the literal pool (lowio: movw r4, #0xb1ec, s_gpio + 0x4c). The
	# offset must fit the 16-bit addend a REL MOVW/MOVT relocation keeps in the instruction.
	python3 - $A/arm.md <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()
old = """   && TARGET_USE_MOVT && GET_CODE (operands[1]) == SYMBOL_REF
   && !flag_pic && !target_word_relocations"""
new = """   && TARGET_USE_MOVT
   && (GET_CODE (operands[1]) == SYMBOL_REF
       || (GET_CODE (operands[1]) == CONST
	   && GET_CODE (XEXP (operands[1], 0)) == PLUS
	   && GET_CODE (XEXP (XEXP (operands[1], 0), 0)) == SYMBOL_REF
	   && CONST_INT_P (XEXP (XEXP (operands[1], 0), 1))
	   && IN_RANGE (INTVAL (XEXP (XEXP (operands[1], 0), 1)),
			-0x8000, 0x7fff)))
   && !flag_pic && !target_word_relocations"""
assert s.count(old) == 1
open(p, 'w').write(s.replace(old, new))
PYEOF
	# x == 0 stored in a register prints as clz rd, rn; lsrs rd, rd, #5 (ARMv5 and later), the
	# define_split Linaro 4.8 backported from trunk; this release has only the conditional
	# rsbs/it/movlo form. Sony's code has the clz form for a comparison with 0 (sysmem
	# UIDEntryIsUnused) and keeps this release's sub/negs/adc form for a comparison with
	# another value (sysmem sceGzipIsValid).
	python3 - $A/arm.md <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()
old = """(define_split
  [(set (match_operand:SI 0 "s_register_operand" "")
	(eq:SI (match_operand:SI 1 "s_register_operand" "")
	       (const_int 0)))
   (clobber (reg:CC CC_REGNUM))]
  "TARGET_32BIT && reload_completed"
"""
new = """(define_split
  [(set (match_operand:SI 0 "s_register_operand" "")
	(eq:SI (match_operand:SI 1 "s_register_operand" "")
	       (const_int 0)))
   (clobber (reg:CC CC_REGNUM))]
  "arm_arch5 && TARGET_32BIT"
  [(set (match_dup 0) (clz:SI (match_dup 1)))
   (set (match_dup 0) (lshiftrt:SI (match_dup 0) (const_int 5)))]
)

"""
assert s.count(old) == 1
open(p, 'w').write(s.replace(old, new + old))
PYEOF
	# The length the branch shortening counts for a register move (mov rd, rm: 2 bytes, as
	# Linaro 4.8's Thumb-2 length attributes give it; this release counts 4) and for a stored
	# condition into a low register (ite; mov; mov: 8, otherwise 10). With 4 per move, branches
	# Sony's compiler made cbz/cbnz come out as cmp; beq (deci4p_rdrfp rdrfpRead).
	python3 - $A/vfp.md $A/thumb2.md <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()
i = s.index('(define_insn "*thumb2_movsi_vfp"')
old = """   (set_attr "pool_range"     "*,*,*,*,1018,4094,*,*,*,*,*,1018,*")"""
assert s.count(old, i, i + 4000) == 1, 'thumb2_movsi_vfp attributes'
new = """   (set_attr "length" "2,4,4,4,4,4,4,4,4,4,4,4,4")\n""" + old
open(p, 'w').write(s[:i] + s[i:].replace(old, new, 1))
p = sys.argv[2]
s = open(p).read()
old = r"""(define_insn "*thumb2_mov_scc"
  [(set (match_operand:SI 0 "s_register_operand" "=r")
	(match_operator:SI 1 "arm_comparison_operator"
	 [(match_operand 2 "cc_register" "") (const_int 0)]))]
  "TARGET_THUMB2"
  "ite\\t%D1\;mov%D1\\t%0, #0\;mov%d1\\t%0, #1"
  [(set_attr "conds" "use")
   (set_attr "length" "10")]"""
new = r"""(define_insn "*thumb2_mov_scc"
  [(set (match_operand:SI 0 "s_register_operand" "=l,r")
	(match_operator:SI 1 "arm_comparison_operator"
	 [(match_operand 2 "cc_register" "") (const_int 0)]))]
  "TARGET_THUMB2"
  "ite\\t%D1\;mov%D1\\t%0, #0\;mov%d1\\t%0, #1"
  [(set_attr "conds" "use")
   (set_attr "length" "8,10")]"""
assert s.count(old) == 1, 'thumb2_mov_scc'
open(p, 'w').write(s.replace(old, new))
PYEOF
	# An unsigned 64-bit comparison is split after reload into cmp and a conditional cmpeq
	# (trunk r197518-197528, Greta Yorsh's series beside the LDRD/STRD peephole2s, with the
	# 16-bit alternatives of r200593-201126), so the cmpeq shares one IT block with the
	# conditional insns that follow (deci4p_rdrfp rdrfpFindFileCache: cmp r5, r3; itt eq;
	# cmpeq r4, r2; moveq r0, #7). This release prints the pair as one insn with its own it.
	python3 - $A/arm.md <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()
old = r"""(define_insn "*arm_cmpdi_unsigned"
  [(set (reg:CC_CZ CC_REGNUM)
	(compare:CC_CZ (match_operand:DI 0 "s_register_operand" "r")
		       (match_operand:DI 1 "arm_di_operand"	"rDi")))]
  "TARGET_32BIT"
  "cmp\\t%R0, %R1\;it eq\;cmpeq\\t%Q0, %Q1"
  [(set_attr "conds" "set")
   (set_attr "length" "8")]
)"""
new = r"""(define_insn_and_split "*arm_cmpdi_unsigned"
  [(set (reg:CC_CZ CC_REGNUM)
	(compare:CC_CZ (match_operand:DI 0 "s_register_operand" "l,r,r")
		       (match_operand:DI 1 "arm_di_operand"	"Py,r,rDi")))]
  "TARGET_32BIT"
  "#"   ; "cmp\\t%R0, %R1\;it eq\;cmpeq\\t%Q0, %Q1"
  "&& reload_completed"
  [(set (reg:CC CC_REGNUM)
	(compare:CC (match_dup 2) (match_dup 3)))
   (cond_exec (eq:SI (reg:CC CC_REGNUM) (const_int 0))
	      (set (reg:CC CC_REGNUM)
		   (compare:CC (match_dup 0) (match_dup 1))))]
  {
    operands[2] = gen_highpart (SImode, operands[0]);
    operands[0] = gen_lowpart (SImode, operands[0]);
    if (CONST_INT_P (operands[1]))
      operands[3] = gen_highpart_mode (SImode, DImode, operands[1]);
    else
      operands[3] = gen_highpart (SImode, operands[1]);
    operands[1] = gen_lowpart (SImode, operands[1]);
  }
  [(set_attr "conds" "set")
   (set_attr "arch" "t2,t2,*")
   (set_attr "length" "6,6,8")]
)"""
assert s.count(old) == 1, 'arm_cmpdi_unsigned'
open(p, 'w').write(s.replace(old, new))
PYEOF
	# 64-bit arithmetic stays in core registers: the NEON alternatives of the DImode
	# patterns are off, the core ones on (trunk r196876 with its default, no
	# -mneon-for-64bits; this release turns the NEON ones on for every tune but Cortex-A8).
	# Sony's code adds 64-bit ticks with adds/adcs (rtc sceRtcTickAddMicroseconds: ldrd, adds,
	# adcs, strd), not vadd.i64.
	python3 - $A/arm.md <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()
old = """	 (and (eq_attr "arch" "onlya8")
	      (eq_attr "tune" "cortexa8"))
	 (const_string "yes")

	 (and (eq_attr "arch" "neon_onlya8")
	      (eq_attr "tune" "cortexa8")
	      (match_test "TARGET_NEON"))
	 (const_string "yes")

	 (and (eq_attr "arch" "nota8")
	      (not (eq_attr "tune" "cortexa8")))
	 (const_string "yes")

	 (and (eq_attr "arch" "neon_nota8")
	      (not (eq_attr "tune" "cortexa8"))
	      (match_test "TARGET_NEON"))
	 (const_string "yes")
"""
new = """	 (and (eq_attr "arch" "onlya8,neon_onlya8")
	      (match_test "TARGET_NEON"))
	 (const_string "yes")
"""
assert s.count(old) == 1, 'arch_enabled a8'
open(p, 'w').write(s.replace(old, new))
PYEOF
	# A subtraction of two registers prints as sub, never rsb with the operands swapped: the
	# rsb alternative of *arm_subsi3_insn takes only an immediate first operand. Sony's kernel
	# code has no register-form rsb (4.00 os0:kd) and uses sub.w also for high registers
	# (sysmem: sub.w lr, r9, r2; init_user_mstate: sub.w r4, r4, r3).
	grep -qF '(minus:SI (match_operand:SI 1 "reg_or_int_operand" "rI,r,r,k,?n")' $A/arm.md
	sed -i 's/(minus:SI (match_operand:SI 1 "reg_or_int_operand" "rI,r,r,k,?n")/(minus:SI (match_operand:SI 1 "reg_or_int_operand" "I,r,r,k,?n")/' $A/arm.md
	# -fuse-caller-save (CodeSourcery's, on at -O2) is off by default: Sony's code keeps a
	# value live across a call to a function of the same file in a callee-saved register
	# (avcodec _audiodecInternalGetInternalError: push {r3, r4, r5, lr}), not in r2/r3.
	grep -q 'OPT_LEVELS_2_PLUS, OPT_fuse_caller_save, NULL, 1' gcc/opts.c
	sed -i '/OPT_LEVELS_2_PLUS, OPT_fuse_caller_save, NULL, 1/d' gcc/opts.c
	# A word load or store that post-increments a low base register by 4 prints as a
	# single-register ldmia/stmia with writeback (16-bit), not ldr/str rt, [rn], #4: Sony's
	# kernel code uses the ldm/stm form (4.00 sysmem, threadmgr, iofilemgr, modulemgr: 104
	# ldm rn!, {rt} and 84 stm rn!, {rt}, against 4 ldr and 5 str post-increments). Likewise a
	# single low-register pop from sp prints as 16-bit pop {rt}, not 32-bit ldr rt, [sp], #4
	# (76 Sony 4.00 os0/kd + libSceFt2 binaries: 93 pop {r0-r7} vs 0 ldr r0-r7, [sp], #4; e.g.
	# libSceFt2 FT_Get_Charmap_Index). Alternatives 4 and 6 of *thumb2_movsi_vfp are the
	# low-register load and store.
	python3 - $A/vfp.md <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()
old = """    case 4:
    case 5:
      return \\"ldr%?\\\\t%0, %1\\";
    case 6:
    case 7:
      return \\"str%?\\\\t%1, %0\\";
    case 8:
      return \\"fmsr%?\\\\t%0, %1\\\\t%@ int\\";"""
new = """    case 4:
    case 6:
      {
	rtx mem = operands[which_alternative == 4 ? 1 : 0];
	rtx reg = operands[which_alternative == 4 ? 0 : 1];
	rtx addr = MEM_P (mem) ? XEXP (mem, 0) : NULL_RTX;
	if (addr && GET_CODE (addr) == POST_INC && REG_P (XEXP (addr, 0)))
	  {
	    if (which_alternative == 4 && REGNO (XEXP (addr, 0)) == SP_REGNUM)
	      {
		output_asm_insn (\\"pop%?\\\\t{%0}\\", &reg);
		return \\"\\";
	      }
	    if (REGNO (XEXP (addr, 0)) <= LAST_LO_REGNUM
		&& REGNO (XEXP (addr, 0)) != REGNO (reg))
	      {
		rtx ops[2];
		ops[0] = XEXP (addr, 0);
		ops[1] = reg;
		output_asm_insn (which_alternative == 4 ? \\"ldmia%?\\\\t%0!, {%1}\\"
				 : \\"stmia%?\\\\t%0!, {%1}\\", ops);
		return \\"\\";
	      }
	  }
      }
      return which_alternative == 4 ? \\"ldr%?\\\\t%0, %1\\" : \\"str%?\\\\t%1, %0\\";
    case 5:
      return \\"ldr%?\\\\t%0, %1\\";
    case 7:
      return \\"str%?\\\\t%1, %0\\";
    case 8:
      return \\"fmsr%?\\\\t%0, %1\\\\t%@ int\\";"""
i = s.index('(define_insn "*thumb2_movsi_vfp"')
assert s.count(old, i, i + 3000) == 1, 'thumb2_movsi_vfp template'
open(p, 'w').write(s[:i] + s[i:].replace(old, new, 1))
PYEOF
	# NEON vector initialization for 32-bit element vectors (V2SI, V2SF, V4SI, V4SF): construct
	# via lane inserts (vmov.32 dN[i], rM) rather than spilling to a temporary stack slot
	# (76 Sony 4.00 os0/kd + libSceFt2 binaries: 121 vmov.32 lane inserts vs 0 vmov.8/vmov.16).
	# Leaving target unclobbered matches Sony's loop-invariant and init-regs behaviour
	# (libSceFt2 FT_Outline_Translate: 18/18 insns exact; lowio sceIftuSetOutputFormat exact).
	python3 - $A/arm.c <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()
old = """  /* Construct the vector in memory one field at a time
     and load the whole vector.  */
  mem = assign_stack_temp (mode, GET_MODE_SIZE (mode));"""
new = """  /* Construct 32-bit element vectors via vmov.32 lane inserts instead of
     spilling to the stack.  */
  if (GET_MODE_SIZE (inner_mode) == 4 && n_elts <= 4)
    {
      if (n_var < n_elts)
	{
	  rtx copy = copy_rtx (vals);
	  for (i = 0; i < n_elts; i++)
	    if (!CONSTANT_P (XVECEXP (copy, 0, i)))
	      XVECEXP (copy, 0, i) = CONST0_RTX (inner_mode);
	  neon_expand_vector_init (target, copy);
	}

      for (i = 0; i < n_elts; i++)
	{
	  x = XVECEXP (vals, 0, i);
	  if (n_var < n_elts && CONSTANT_P (x))
	    continue;
	  x = copy_to_mode_reg (inner_mode, x);
	  switch (mode)
	    {
	    case V2SImode:
	      emit_insn (gen_neon_vset_lanev2si (target, x, target, GEN_INT (i)));
	      break;
	    case V4SImode:
	      emit_insn (gen_neon_vset_lanev4si (target, x, target, GEN_INT (i)));
	      break;
	    case V2SFmode:
	      emit_insn (gen_neon_vset_lanev2sf (target, x, target, GEN_INT (i)));
	      break;
	    case V4SFmode:
	      emit_insn (gen_neon_vset_lanev4sf (target, x, target, GEN_INT (i)));
	      break;
	    default:
	      gcc_unreachable ();
	    }
	}
      return;
    }

""" + old
assert s.count(old) == 1, 'neon_expand_vector_init'
open(p, 'w').write(s.replace(old, new, 1))
PYEOF
	# Signed high-part 32x32 multiply uses ARMv6+ smmul rather than smull with a scratch
	# register (76 Sony 4.00 os0/kd + libSceFt2 binaries: 129 smmul; libSceFt2 FT_Angle_Diff
	# and FT_Match_Size exact).
	python3 - $A/arm.md <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()
start = s.index('(define_expand "smulsi3_highpart"')
end = s.index('(define_expand "umulsi3_highpart"')
new = r"""(define_expand "smulsi3_highpart"
  [(set (match_operand:SI 0 "s_register_operand" "")
	(truncate:SI
	 (lshiftrt:DI
	  (mult:DI
	   (sign_extend:DI (match_operand:SI 1 "s_register_operand" ""))
	   (sign_extend:DI (match_operand:SI 2 "s_register_operand" "")))
	  (const_int 32))))]
  "TARGET_32BIT && arm_arch3m"
  {
    if (arm_arch6 && TARGET_DSP_MULTIPLY)
      emit_insn (gen_smulsi3_highpart_v6 (operands[0], operands[1],
					  operands[2]));
    else
      emit_insn (gen_smulsi3_highpart_nov6 (operands[0], operands[1],
					    operands[2]));
    DONE;
  }
)

(define_insn "smulsi3_highpart_nov6"
  [(set (match_operand:SI 0 "s_register_operand" "=&r,&r")
	(truncate:SI
	 (lshiftrt:DI
	  (mult:DI
	   (sign_extend:DI (match_operand:SI 1 "s_register_operand" "%0,r"))
	   (sign_extend:DI (match_operand:SI 2 "s_register_operand" "r,r")))
	  (const_int 32))))
   (clobber (match_scratch:SI 3 "=&r,&r"))]
  "TARGET_32BIT && arm_arch3m && !(arm_arch6 && TARGET_DSP_MULTIPLY)"
  "smull%?\\t%3, %0, %2, %1"
  [(set_attr "insn" "smull")
   (set_attr "predicable" "yes")]
)

(define_insn "smulsi3_highpart_v6"
  [(set (match_operand:SI 0 "s_register_operand" "=r")
	(truncate:SI
	 (lshiftrt:DI
	  (mult:DI
	   (sign_extend:DI (match_operand:SI 1 "s_register_operand" "r"))
	   (sign_extend:DI (match_operand:SI 2 "s_register_operand" "r")))
	  (const_int 32))))]
  "TARGET_32BIT && arm_arch6 && TARGET_DSP_MULTIPLY"
  "smmul%?\\t%0, %2, %1"
  [(set_attr "insn" "smmul")
   (set_attr "predicable" "yes")]
)

(define_insn "*smulsi3_highpart_v6_ashr"
  [(set (match_operand:SI 0 "s_register_operand" "=r")
	(truncate:SI
	 (ashiftrt:DI
	  (mult:DI
	   (sign_extend:DI (match_operand:SI 1 "s_register_operand" "r"))
	   (sign_extend:DI (match_operand:SI 2 "s_register_operand" "r")))
	  (const_int 32))))]
  "TARGET_32BIT && arm_arch6 && TARGET_DSP_MULTIPLY"
  "smmul%?\\t%0, %2, %1"
  [(set_attr "insn" "smmul")
   (set_attr "predicable" "yes")]
)

"""
open(p, 'w').write(s[:start] + new + s[end:])
PYEOF
	# Thumb-2 low-register alternatives for mul, and, ior, xor (trunk r200593-201126): when
	# operands are low registers, prefer rd == rm for mul (matching 16-bit muls <Rdm>,<Rn>,<Rdm>)
	# and rd == rn for and/ior/xor (libSceFt2: 61/0 mul rd==rm, 43/0 eor/orr/and rd==rn; turns
	# FT_Match_Size, FT_Matrix_Multiply, and FT_MulFix exact).
	python3 - $A/arm.md <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()

old_mul = r"""(define_insn "*arm_mulsi3_v6"
  [(set (match_operand:SI          0 "s_register_operand" "=r")
	(mult:SI (match_operand:SI 1 "s_register_operand" "r")
		 (match_operand:SI 2 "s_register_operand" "r")))]
  "TARGET_32BIT && arm_arch6"
  "mul%?\\t%0, %1, %2"
  [(set_attr "insn" "mul")
   (set_attr "predicable" "yes")]
)"""
new_mul = r"""(define_insn "*arm_mulsi3_v6"
  [(set (match_operand:SI          0 "s_register_operand" "=l,r")
	(mult:SI (match_operand:SI 1 "s_register_operand" "%0,r")
		 (match_operand:SI 2 "s_register_operand" "l,r")))]
  "TARGET_32BIT && arm_arch6"
  "@
   mul%?\\t%0, %2, %1
   mul%?\\t%0, %1, %2"
  [(set_attr "insn" "mul")
   (set_attr "arch" "t2,*")
   (set_attr "predicable" "yes")]
)"""
assert s.count(old_mul) == 1, 'arm_mulsi3_v6'
s = s.replace(old_mul, new_mul, 1)

old_and = r"""(define_insn_and_split "*arm_andsi3_insn"
  [(set (match_operand:SI         0 "s_register_operand" "=r,r,r,r")
	(and:SI (match_operand:SI 1 "s_register_operand" "r,r,r,r")
		(match_operand:SI 2 "reg_or_int_operand" "I,K,r,?n")))]
  "TARGET_32BIT"
  "@
   and%?\\t%0, %1, %2
   bic%?\\t%0, %1, #%B2
   and%?\\t%0, %1, %2
   #"
  "TARGET_32BIT
   && CONST_INT_P (operands[2])
   && !(const_ok_for_arm (INTVAL (operands[2]))
	|| const_ok_for_arm (~INTVAL (operands[2])))"
  [(clobber (const_int 0))]
  "
  arm_split_constant  (AND, SImode, curr_insn, 
	               INTVAL (operands[2]), operands[0], operands[1], 0);
  DONE;
  "
  [(set_attr "length" "4,4,4,16")
   (set_attr "predicable" "yes")
   (set_attr "type" 	"simple_alu_imm,simple_alu_imm,*,simple_alu_imm")]
)"""
new_and = r"""(define_insn_and_split "*arm_andsi3_insn"
  [(set (match_operand:SI         0 "s_register_operand" "=l,r,r,r,r")
	(and:SI (match_operand:SI 1 "s_register_operand" "%0,r,r,r,r")
		(match_operand:SI 2 "reg_or_int_operand" "l,I,K,r,?n")))]
  "TARGET_32BIT"
  "@
   and%?\\t%0, %1, %2
   and%?\\t%0, %1, %2
   bic%?\\t%0, %1, #%B2
   and%?\\t%0, %1, %2
   #"
  "TARGET_32BIT
   && CONST_INT_P (operands[2])
   && !(const_ok_for_arm (INTVAL (operands[2]))
	|| const_ok_for_arm (~INTVAL (operands[2])))"
  [(clobber (const_int 0))]
  "
  arm_split_constant  (AND, SImode, curr_insn, 
	               INTVAL (operands[2]), operands[0], operands[1], 0);
  DONE;
  "
  [(set_attr "length" "4,4,4,4,16")
   (set_attr "arch" "t2,*,*,*,*")
   (set_attr "predicable" "yes")
   (set_attr "type" 	"*,simple_alu_imm,simple_alu_imm,*,simple_alu_imm")]
)"""
assert s.count(old_and) == 1, 'arm_andsi3_insn'
s = s.replace(old_and, new_and, 1)

old_ior = r"""(define_insn_and_split "*iorsi3_insn"
  [(set (match_operand:SI 0 "s_register_operand" "=r,r,r,r")
	(ior:SI (match_operand:SI 1 "s_register_operand" "%r,r,r,r")
		(match_operand:SI 2 "reg_or_int_operand" "I,K,r,?n")))]
  "TARGET_32BIT"
  "@
   orr%?\\t%0, %1, %2
   orn%?\\t%0, %1, #%B2
   orr%?\\t%0, %1, %2
   #"
  "TARGET_32BIT
   && CONST_INT_P (operands[2])
   && !(const_ok_for_arm (INTVAL (operands[2]))
        || (TARGET_THUMB2 && const_ok_for_arm (~INTVAL (operands[2]))))"
  [(clobber (const_int 0))]
{
  arm_split_constant (IOR, SImode, curr_insn, 
                      INTVAL (operands[2]), operands[0], operands[1], 0);
  DONE;
}
  [(set_attr "length" "4,4,4,16")
   (set_attr "arch" "32,t2,32,32")
   (set_attr "predicable" "yes")
   (set_attr "type" "simple_alu_imm,simple_alu_imm,*,*")]
)"""
new_ior = r"""(define_insn_and_split "*iorsi3_insn"
  [(set (match_operand:SI 0 "s_register_operand" "=l,r,r,r,r")
	(ior:SI (match_operand:SI 1 "s_register_operand" "%0,r,r,r,r")
		(match_operand:SI 2 "reg_or_int_operand" "l,I,K,r,?n")))]
  "TARGET_32BIT"
  "@
   orr%?\\t%0, %1, %2
   orr%?\\t%0, %1, %2
   orn%?\\t%0, %1, #%B2
   orr%?\\t%0, %1, %2
   #"
  "TARGET_32BIT
   && CONST_INT_P (operands[2])
   && !(const_ok_for_arm (INTVAL (operands[2]))
        || (TARGET_THUMB2 && const_ok_for_arm (~INTVAL (operands[2]))))"
  [(clobber (const_int 0))]
{
  arm_split_constant (IOR, SImode, curr_insn, 
                      INTVAL (operands[2]), operands[0], operands[1], 0);
  DONE;
}
  [(set_attr "length" "4,4,4,4,16")
   (set_attr "arch" "t2,32,t2,32,32")
   (set_attr "predicable" "yes")
   (set_attr "type" "*,simple_alu_imm,simple_alu_imm,*,*")]
)"""
assert s.count(old_ior) == 1, 'iorsi3_insn'
s = s.replace(old_ior, new_ior, 1)

old_xor = r"""(define_insn_and_split "*arm_xorsi3"
  [(set (match_operand:SI         0 "s_register_operand" "=r,r,r")
	(xor:SI (match_operand:SI 1 "s_register_operand" "%r,r,r")
		(match_operand:SI 2 "reg_or_int_operand" "I,r,?n")))]
  "TARGET_32BIT"
  "@
   eor%?\\t%0, %1, %2
   eor%?\\t%0, %1, %2
   #"
  "TARGET_32BIT
   && CONST_INT_P (operands[2])
   && !const_ok_for_arm (INTVAL (operands[2]))"
  [(clobber (const_int 0))]
{
  arm_split_constant (XOR, SImode, curr_insn,
                      INTVAL (operands[2]), operands[0], operands[1], 0);
  DONE;
}
  [(set_attr "length" "4,4,16")
   (set_attr "predicable" "yes")
   (set_attr "type"  "simple_alu_imm,*,*")]
)"""
new_xor = r"""(define_insn_and_split "*arm_xorsi3"
  [(set (match_operand:SI         0 "s_register_operand" "=l,r,r,r")
	(xor:SI (match_operand:SI 1 "s_register_operand" "%0,r,r,r")
		(match_operand:SI 2 "reg_or_int_operand" "l,I,r,?n")))]
  "TARGET_32BIT"
  "@
   eor%?\\t%0, %1, %2
   eor%?\\t%0, %1, %2
   eor%?\\t%0, %1, %2
   #"
  "TARGET_32BIT
   && CONST_INT_P (operands[2])
   && !const_ok_for_arm (INTVAL (operands[2]))"
  [(clobber (const_int 0))]
{
  arm_split_constant (XOR, SImode, curr_insn,
                      INTVAL (operands[2]), operands[0], operands[1], 0);
  DONE;
}
  [(set_attr "length" "4,4,4,16")
   (set_attr "arch" "t2,*,*,*")
   (set_attr "predicable" "yes")
   (set_attr "type"  "*,simple_alu_imm,*,*")]
)"""
assert s.count(old_xor) == 1, 'arm_xorsi3'
s = s.replace(old_xor, new_xor, 1)

open(p, 'w').write(s)
PYEOF
	# Run peephole2 again after sched2 so adjacent ldr/str pairs brought together by
	# pass_reorder_blocks (libSceFt2 FT_List_Add, FT_List_Insert) or pass_sched2 (libSceFt2
	# FT_GlyphLoader_Done/Reset, FT_Outline_Reverse; sysmem sceKernelSysrootAppMgrSpawnProcess;
	# threadmgr sceKernelFinalizeFastMutex; libgxm_es4 sceGxmTextureGetMinFilter) coalesce into
	# ldrd/strd or ldm/stm without disturbing sched2's instruction order.
	python3 - gcc/tree-pass.h gcc/recog.c gcc/passes.c <<'PYEOF'
import sys
th, rc, pc = sys.argv[1:4]

s = open(th).read()
anchor = "extern struct rtl_opt_pass pass_peephole2;\n"
assert s.count(anchor) == 1
open(th, 'w').write(s.replace(anchor, anchor + "extern struct rtl_opt_pass pass_peephole2_2;\n", 1))

s = open(rc).read()
anchor2 = """struct rtl_opt_pass pass_peephole2 =
{
 {
  RTL_PASS,
  "peephole2",                          /* name */
  OPTGROUP_NONE,                        /* optinfo_flags */
  gate_handle_peephole2,                /* gate */
  rest_of_handle_peephole2,             /* execute */
  NULL,                                 /* sub */
  NULL,                                 /* next */
  0,                                    /* static_pass_number */
  TV_PEEPHOLE2,                         /* tv_id */
  0,                                    /* properties_required */
  0,                                    /* properties_provided */
  0,                                    /* properties_destroyed */
  0,                                    /* todo_flags_start */
  TODO_df_finish | TODO_verify_rtl_sharing |
  0                                    /* todo_flags_finish */
 }
};"""
assert s.count(anchor2) == 1
add2 = anchor2.replace("pass_peephole2 =", "pass_peephole2_2 =").replace('"peephole2"', '"peephole2_2"')
open(rc, 'w').write(s.replace(anchor2, anchor2 + "\n\n" + add2, 1))

s = open(pc).read()
anchor3 = "\t  NEXT_PASS (pass_sched2);\n"
assert s.count(anchor3) == 1
open(pc, 'w').write(s.replace(anchor3, anchor3 + "\t  NEXT_PASS (pass_peephole2_2);\n", 1))
PYEOF
	# A DImode and with a constant is split into its SImode halves when it is expanded if each
	# half is an and/bic immediate (or 0 or -1), so a half the constant decides needs no load
	# (buserror busErrorIntrHandler tests a 64-bit flag with ldr r3, [r6, #0x18]; movs r5, #0;
	# and r4, r3, #3; orrs.w r3, r4, r5). Any other constant goes into a register pair and the
	# and stays whole until reload (acmgr SceSblACMgrForDriver_5F9AF49C: ldm.w sp, {r1, r2};
	# and.w r4, r1, r0; movt r3, #0xfff0; and.w r5, r2, r3).
	python3 - $A/arm.md <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()
old = """(define_expand "anddi3"
  [(set (match_operand:DI         0 "s_register_operand" "")
	(and:DI (match_operand:DI 1 "s_register_operand" "")
		(match_operand:DI 2 "neon_inv_logic_op2" "")))]
  "TARGET_32BIT"
  ""
)"""
new = """(define_expand "anddi3"
  [(set (match_operand:DI         0 "s_register_operand" "")
	(and:DI (match_operand:DI 1 "s_register_operand" "")
		(match_operand:DI 2 "nonmemory_operand" "")))]
  "TARGET_32BIT"
  "
  if (!CONST_INT_P (operands[2]))
    {
      if (!neon_inv_logic_op2 (operands[2], DImode))
	operands[2] = force_reg (DImode, operands[2]);
    }
  else if (!TARGET_IWMMXT)
    {
      rtx lo = gen_lowpart (SImode, operands[2]);
      rtx hi = gen_highpart_mode (SImode, DImode, operands[2]);

      if (const_ok_for_op (INTVAL (lo), AND) && const_ok_for_op (INTVAL (hi), AND))
	{
	  rtx low  = simplify_gen_binary (AND, SImode,
					  gen_lowpart (SImode, operands[1]), lo);
	  rtx high = simplify_gen_binary (AND, SImode,
					  gen_highpart (SImode, operands[1]), hi);

	  emit_insn (gen_rtx_SET (VOIDmode, gen_lowpart (SImode, operands[0]), low));
	  emit_insn (gen_rtx_SET (VOIDmode, gen_highpart (SImode, operands[0]), high));
	  DONE;
	}
      operands[2] = force_reg (DImode, operands[2]);
    }
  else
    operands[2] = force_reg (DImode, operands[2]);
  "
)"""
assert s.count(old) == 1
open(p, 'w').write(s.replace(old, new))
PYEOF
}

if [ ! -x $AS ]; then
	echo "$AS is missing: run toolchains/build-binutils.sh first" >&2
	exit 1
fi

mkdir -p $D
if [ ! -f $D/$A ]; then
	curl -fsSL -o $D/$A.part $URL
	mv $D/$A.part $D/$A
fi
echo "$SHA256  $D/$A" | sha256sum -c --quiet

rm -rf $W/$T && mkdir -p $W && tar -xjf $D/$A -C $W
cd $W/$T
patch -p1 -s < $S/strong-full.diff
[ "$RAW" = 1 ] || corrections

B=$W/build-$(basename $P)
rm -rf $B && mkdir -p $B && cd $B
CC="gcc -std=gnu89 -fcommon -w" CXX="g++ -std=gnu++98 -fpermissive -w" $W/$T/configure \
	--target=arm-none-eabi --prefix=$P --enable-languages=$LANGS --disable-multilib \
	--disable-nls --without-headers --with-newlib --disable-libssp --disable-shared \
	--disable-threads --with-as=$AS > configure.log 2>&1
make all-gcc -j8 > make.log 2>&1
make install-gcc > install.log 2>&1
echo "built $P"
