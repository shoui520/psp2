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
W=${WORKDIR:-$HOME/gcc48-csl}                      # build on the machine's own disk (fast)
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
	# Thumb-2 short constant forms (arm_emit_movpair): when both 16-bit halves are non-zero,
	# emit movw+lsls, mov#-1+lsrs, movw+rsbs, movw+mvns, or mov.w+adds/subs #k into a fresh
	# pseudo subtarget when strictly shorter than movw/movt (lowio 0x3d090, 0x2dc6c0, 0x1ff00,
	# 0x7fffff, 0xffff04f0, 0x407ffff; rtc sceRtcTickAddSeconds/Days; threadmgr 0x17fffff).
	# Also split pre-reload symbol+offset (CONST) movw/movt pairs via ZERO_EXTRACT so df_lr
	# tracks the partial-def destination backwards like Sony's compiler (lowio PervasiveInit,
	# GpioInit, sceIftuConvert; motion; nskbl sceSblTzsBridgeInit).
	python3 - $A/arm.md $A/arm.c <<'PYEOF'
import sys
md, ac = sys.argv[1:3]

s = open(md).read()
anchor = '(define_insn "*arm_movt"'
assert s.count(anchor) == 1, 'arm_movt anchor'
insns = r'''(define_insn "*arm_movw_ze"
  [(set (zero_extract:SI (match_operand:SI 0 "s_register_operand" "+r")
			 (const_int 16)
			 (const_int 0))
	(high:SI (match_operand:SI 1 "general_operand" "i")))]
  "TARGET_32BIT && TARGET_USE_MOVT"
  "movw%?\t%0, #:lower16:%c1"
  [(set_attr "predicable" "yes")
   (set_attr "type" "simple_alu_imm")
   (set_attr "insn" "mov")
   (set_attr "length" "4")]
)

(define_insn "*arm_movt_ze"
  [(set (zero_extract:SI (match_operand:SI 0 "s_register_operand" "+r")
			 (const_int 16)
			 (const_int 16))
	(high:SI (match_operand:SI 1 "general_operand" "i")))]
  "TARGET_32BIT && TARGET_USE_MOVT"
  "movt%?\t%0, #:upper16:%c1"
  [(set_attr "predicable" "yes")
   (set_attr "length" "4")]
)

'''
open(md, 'w').write(s.replace(anchor, insns + anchor, 1))

s = open(ac).read()
old = """      HOST_WIDE_INT val = INTVAL (src);
      emit_set_insn (dest, GEN_INT (val & 0x0000ffff));"""
new = """      HOST_WIDE_INT val = INTVAL (src);
      unsigned HOST_WIDE_INT u = val & 0xffffffff;
      if (TARGET_THUMB2 && (u & 0xffff) != 0 && (u >> 16) != 0)
	{
	  rtx tmp = can_create_pseudo_p () ? gen_reg_rtx (SImode) : dest;
	  /* bytes: movs #imm8 2, movw 4, movt 4, mov.w #-1 4, narrow shift/neg/mvn 2 */
	  int pair = ((u & 0xffff) <= 0xff ? 2 : 4) + 4;
	  int n = ctz_hwi (u);
	  unsigned HOST_WIDE_INT x;
	  if ((x = u >> n) <= 0xffff && (x <= 0xff ? 2 : 4) + 2 < pair)
	    {
	      emit_set_insn (tmp, GEN_INT (x));
	      emit_set_insn (dest, gen_rtx_ASHIFT (SImode, tmp, GEN_INT (n)));
	      return;
	    }
	  if (exact_log2 (u + 1) > 0 && 4 + 2 < pair)
	    {
	      emit_set_insn (tmp, constm1_rtx);
	      emit_set_insn (dest, gen_rtx_LSHIFTRT (SImode, tmp,
						     GEN_INT (32 - exact_log2 (u + 1))));
	      return;
	    }
	  if ((x = (-u) & 0xffffffff) <= 0xffff && (x <= 0xff ? 2 : 4) + 2 < pair)
	    {
	      emit_set_insn (tmp, GEN_INT (x));
	      emit_set_insn (dest, gen_rtx_NEG (SImode, tmp));
	      return;
	    }
	  if ((x = ~u & 0xffffffff) <= 0xffff && (x <= 0xff ? 2 : 4) + 2 < pair)
	    {
	      emit_set_insn (tmp, GEN_INT (x));
	      emit_set_insn (dest, gen_rtx_NOT (SImode, tmp));
	      return;
	    }
	  if ((u & 0xffff) > 0xff)
	    {
	      int k;
	      for (k = 1; k <= 255; k++)
		{
		  HOST_WIDE_INT up = trunc_int_for_mode (u + k, SImode);
		  HOST_WIDE_INT dn = trunc_int_for_mode (u - k, SImode);
		  if (const_ok_for_arm (up) || const_ok_for_arm (dn))
		    {
		      bool sub = const_ok_for_arm (up);
		      emit_set_insn (tmp, GEN_INT (sub ? up : dn));
		      emit_set_insn (dest, plus_constant (SImode, tmp,
							  sub ? -k : k));
		      return;
		    }
		}
	    }
	}
      emit_set_insn (dest, GEN_INT (val & 0x0000ffff));"""
assert s.count(old) == 1, 'arm_emit_movpair const'
s = s.replace(old, new, 1)

old_sym = """   emit_set_insn (dest, gen_rtx_HIGH (SImode, src));
   emit_set_insn (dest, gen_rtx_LO_SUM (SImode, dest, src));"""
new_sym = """   if (!reload_completed && GET_CODE (src) == CONST)
     {
       emit_set_insn (gen_rtx_ZERO_EXTRACT (SImode, dest, GEN_INT (16), GEN_INT (0)),
		      gen_rtx_HIGH (SImode, src));
       emit_set_insn (gen_rtx_ZERO_EXTRACT (SImode, dest, GEN_INT (16), GEN_INT (16)),
		      gen_rtx_HIGH (SImode, src));
       return;
     }
   emit_set_insn (dest, gen_rtx_HIGH (SImode, src));
   emit_set_insn (dest, gen_rtx_LO_SUM (SImode, dest, src));"""
assert s.count(old_sym) == 1, 'arm_emit_movpair sym'
open(ac, 'w').write(s.replace(old_sym, new_sym, 1))
PYEOF
	# Narrow 32-bit bic rd, rd, rm to 16-bit flag-setting bics rd, rm in thumb2_reorg when CC
	# is dead and both operands are low registers (lowio GpioSetSubIntr, A1B5A462).
	python3 - $A/arm.c $A/thumb2.md <<'PYEOF'
import sys
ac, t2 = sys.argv[1:3]

s = open(ac).read()
old = """		    case AND:
		    case IOR:
		    case XOR:
		      /* ANDS <Rdn>,<Rm>  */
		      if (rtx_equal_p (dst, op0)"""
new = """		    case AND:
		      if (GET_CODE (op0) == NOT)
			{
			  /* BICS <Rdn>,<Rm>  */
			  if (rtx_equal_p (dst, op1)
			      && low_register_operand (XEXP (op0, 0), SImode))
			    action = CONV;
			  break;
			}
		      /* fall through */
		    case IOR:
		    case XOR:
		      /* ANDS <Rdn>,<Rm>  */
		      if (rtx_equal_p (dst, op0)"""
assert s.count(old) == 1, 'thumb2_reorg bics'
open(ac, 'w').write(s.replace(old, new, 1))

s = open(t2).read()
anchor = '(define_insn "*thumb2_shiftsi3_short"'
pat = r'''(define_insn "*thumb2_bicsi3_short"
  [(set (match_operand:SI 0 "low_register_operand" "=l")
	(and:SI (not:SI (match_operand:SI 2 "low_register_operand" "l"))
		(match_operand:SI 1 "low_register_operand" "0")))
   (clobber (reg:CC CC_REGNUM))]
  "TARGET_THUMB2 && reload_completed"
  "bic%!\t%0, %1, %2"
  [(set_attr "predicable" "yes")
   (set_attr "length" "2")]
)

'''
assert s.count(anchor) == 1, 'thumb2_bicsi3_short anchor'
open(t2, 'w').write(s.replace(anchor, pat + anchor, 1))
PYEOF
	# Peephole LDRD/STRD rules observed across Sony's kernel corpus:
	# * refuse peephole LDRD when either destination is the base register (0 non-consecutive
	#   base-overwriting LDRDs across 75 Sony 4.00 kernel rx segments);
	# * strip alias info on peephole LDRD memory operands (lowio IftuIntrHandler, sceIftuEnable,
	#   D64F4C6B; iofilemgr vfsChstat; nskbl smsc_proxy);
	# * make peephole STRD memory operands conflict with frame accesses so epilogue pop stays
	#   after symbol-based strd while passing plain str (lowio 97BFEA76, B508822B).
	python3 - $A/arm.c <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()

old_raw = """  /* Make sure there is no dependency between the individual loads.  */
  if (load && REGNO (operands[0]) == REGNO (base))
    return false; /* RAW */
"""
new_raw = """  /* Make sure there is no dependency between the individual loads.  */
  if (load && REGNO (operands[0]) == REGNO (base))
    return false; /* RAW */
  if (load && REGNO (operands[1]) == REGNO (base))
    return false;
"""
assert s.count(old_raw) == 1, 'ldrd nobase'
s = s.replace(old_raw, new_raw, 1)

head = '\nbool\ngen_operands_ldrd_strd (rtx *operands, bool load,'
assert s.count(head) == 1, 'gen_operands_ldrd_strd head'
i = s.index(head)
s = s.replace(head, '\nstatic bool\ngen_operands_ldrd_strd_1 (rtx *operands, bool load,', 1)
j = s.index('\n}\n', i) + 3
wrapper = """
bool
gen_operands_ldrd_strd (rtx *operands, bool load, bool const_store, bool commute)
{
  int i;

  if (!gen_operands_ldrd_strd_1 (operands, load, const_store, commute))
    return false;
  if (load)
    for (i = 2; i < 4; i++)
      {
	operands[i] = shallow_copy_rtx (operands[i]);
	set_mem_alias_set (operands[i], 0);
	set_mem_expr (operands[i], NULL_TREE);
      }
  else
    for (i = 2; i < 4; i++)
      if (MEM_ALIAS_SET (operands[i]) != 0)
	{
	  alias_set_type set = new_alias_set ();

	  record_alias_subset (MEM_ALIAS_SET (operands[i]), set);
	  record_alias_subset (get_frame_alias_set (), set);
	  operands[i] = shallow_copy_rtx (operands[i]);
	  set_mem_alias_set (operands[i], set);
	}
  return true;
}
"""
open(p, 'w').write(s[:j] + wrapper + s[j:])
PYEOF
	# Cortex-A9 byte load (ldrb/ldrsb) to ALU consumer reading the loaded register has
	# latency 4 instead of the 3-cycle load1_2 -> dp bypass (lowio sceDsiStopDisplay,
	# ScePwmForDriver_0374213C; bt; iofilemgr: +9 exact, 0 losses).
	python3 - $A/arm.c <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()

assert s.count('arm_adjust_cost (rtx insn, rtx link, rtx dep, int cost)\n{') == 1
i = s.index('arm_adjust_cost (rtx insn, rtx link, rtx dep, int cost)\n{')
j = s.rfind('\nstatic', 0, i)
helper = """
static bool
arm_a9_byte_load_alu_dep_p (rtx insn, rtx dep)
{
  enum attr_type dt, it;
  int lat;
  rtx set;

  if (recog_memoized (dep) < 0 || recog_memoized (insn) < 0)
    return false;
  dt = get_attr_type (dep);
  if (dt != TYPE_LOAD_BYTE)
    return false;
  it = get_attr_type (insn);
  if (it != TYPE_ALU_REG && it != TYPE_SIMPLE_ALU_IMM && it != TYPE_ALU_SHIFT
      && it != TYPE_ALU_SHIFT_REG && it != TYPE_SIMPLE_ALU_SHIFT)
    return false;
  lat = insn_default_latency (insn);
  if (lat != 2 && lat != 3)
    return false;
  set = single_set (dep);
  return set && reg_referenced_p (SET_DEST (set), PATTERN (insn));
}

"""
s = s[:j] + '\n' + helper + s[j + 1:]

old = """  if (current_tune->sched_adjust_cost != NULL)
    {
      if (!current_tune->sched_adjust_cost (insn, link, dep, &cost))
	return cost;
    }"""
new = """  if (REG_NOTE_KIND (link) == 0 && arm_tune_cortex_a9
      && arm_a9_byte_load_alu_dep_p (insn, dep))
    return 4;

""" + old
assert s.count(old) == 1, 'arm_adjust_cost hook'
open(p, 'w').write(s.replace(old, new, 1))
PYEOF
	# Thumb-2 address legitimization for (plus reg symbol/const): force the symbol operand
	# into a pointer register while preserving operand order (lowio ScePervasiveForDriver_243D0E78,
	# 91C80C41; acmgr FF7125DE; nskbl/skbl SerialDebugPutchar).
	python3 - $A/arm.c <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()
old = """  if (!TARGET_ARM)
    {
      /* TODO: legitimize_address for Thumb2.  */
      if (TARGET_THUMB2)
        return x;
      return thumb_legitimize_address (x, orig_x, mode);
    }"""
new = """  if (!TARGET_ARM)
    {
      /* TODO: legitimize_address for Thumb2.  */
      if (TARGET_THUMB2)
	{
	  if (GET_CODE (x) == PLUS)
	    {
	      rtx xop0 = XEXP (x, 0);
	      rtx xop1 = XEXP (x, 1);
	      if (GET_CODE (xop1) == SYMBOL_REF || GET_CODE (xop1) == CONST)
		{
		  xop1 = force_reg (SImode, xop1);
		  mark_reg_pointer (xop1, BITS_PER_UNIT);
		  return gen_rtx_PLUS (SImode, xop0, xop1);
		}
	      if (GET_CODE (xop0) == SYMBOL_REF || GET_CODE (xop0) == CONST)
		{
		  xop0 = force_reg (SImode, xop0);
		  mark_reg_pointer (xop0, BITS_PER_UNIT);
		  return gen_rtx_PLUS (SImode, xop0, xop1);
		}
	    }
	  return x;
	}
      return thumb_legitimize_address (x, orig_x, mode);
    }"""
assert s.count(old) == 1, 'arm_legitimize_address'
open(p, 'w').write(s.replace(old, new, 1))
PYEOF
	# Expression expansion (expr.c):
	# * force symbol/const base into a register when expanding &sym[i] (EXPAND_NORMAL) and
	#   &sym.field (modifier < EXPAND_SUM) so base registers stay shareable (lowio sceIftuDisable,
	#   DsiSysEvent; motion);
	# * fold constant byte offset before variable offset_rtx in expand_assignment when
	#   MEM_ALIGN >= mode alignment (trunk 2014-05-28 stores-only; lowio 8610B795).
	python3 - gcc/expr.c <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()

old_var = """      if (modifier != EXPAND_NORMAL)
	result = force_operand (result, NULL);
      tmp = expand_expr (offset, NULL_RTX, tmode,"""
new_var = """      if (modifier != EXPAND_NORMAL)
	result = force_operand (result, NULL);
      else if (GET_CODE (result) == SYMBOL_REF || GET_CODE (result) == CONST)
	result = force_reg (tmode, result);
      tmp = expand_expr (offset, NULL_RTX, tmode,"""
assert s.count(old_var) == 1, 'expr addr var'
s = s.replace(old_var, new_var, 1)

old_const = """      result = convert_memory_address_addr_space (tmode, result, as);
      result = plus_constant (tmode, result, bitpos / BITS_PER_UNIT);
      if (modifier < EXPAND_SUM)
	result = force_operand (result, target);"""
new_const = """      result = convert_memory_address_addr_space (tmode, result, as);
      if (modifier < EXPAND_SUM && GET_CODE (result) == SYMBOL_REF)
	result = force_reg (tmode, result);
      result = plus_constant (tmode, result, bitpos / BITS_PER_UNIT);
      if (modifier < EXPAND_SUM)
	result = force_operand (result, target);"""
assert s.count(old_const) == 1, 'expr addr const'
s = s.replace(old_const, new_const, 1)

old_bp = """	  if (MEM_P (to_rtx)
	      && GET_MODE (to_rtx) == BLKmode
	      && GET_MODE (XEXP (to_rtx, 0)) != VOIDmode
	      && bitsize > 0
	      && (bitpos % bitsize) == 0
	      && (bitsize % GET_MODE_ALIGNMENT (mode1)) == 0
	      && MEM_ALIGN (to_rtx) == GET_MODE_ALIGNMENT (mode1))
	    {
	      to_rtx = adjust_address (to_rtx, mode1, bitpos / BITS_PER_UNIT);
	      bitpos = 0;
	    }
"""
new_bp = """	  if (mode1 != VOIDmode
	      && bitpos != 0
	      && bitsize > 0
	      && (bitpos % bitsize) == 0
	      && (bitsize % GET_MODE_ALIGNMENT (mode1)) == 0
	      && MEM_ALIGN (to_rtx) >= GET_MODE_ALIGNMENT (mode1))
	    {
	      to_rtx = adjust_address (to_rtx, mode1, bitpos / BITS_PER_UNIT);
	      bitregion_start = 0;
	      if (bitregion_end >= (unsigned HOST_WIDE_INT) bitpos)
		bitregion_end -= bitpos;
	      bitpos = 0;
	    }
"""
assert s.count(old_bp) == 1, 'expr expand_assignment bytepos'
open(p, 'w').write(s.replace(old_bp, new_bp, 1))
PYEOF
	# cond_exec if-conversion moves a movable non-adjacent ELSE block after THEN when neither
	# arm stores to memory, undoing the move if conversion fails (iofilemgr *ForUser ioPuidError
	# tails: +20 exact, 0 losses).
	python3 - gcc/ifcvt.c <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()

helper = """
static basic_block ifcvt_moved_else_from;

static void
ifcvt_move_block_after (basic_block bb, basic_block after)
{
  rtx first = BB_HEAD (bb), last = BB_END (bb), dest = BB_END (after);

  if (NEXT_INSN (last) && BARRIER_P (NEXT_INSN (last)))
    last = NEXT_INSN (last);
  if (NEXT_INSN (dest) && BARRIER_P (NEXT_INSN (dest)))
    dest = NEXT_INSN (dest);
  reorder_insns_nobb (first, last, dest);
  unlink_block (bb);
  link_block (bb, after);
}

static void
ifcvt_note_mem_store (rtx x, const_rtx pat ATTRIBUTE_UNUSED, void *data)
{
  if (MEM_P (x))
    *(bool *) data = true;
}

static bool
ifcvt_block_stores_p (basic_block bb)
{
  rtx insn;
  bool stores = false;

  FOR_BB_INSNS (bb, insn)
    if (NONDEBUG_INSN_P (insn))
      note_stores (PATTERN (insn), ifcvt_note_mem_store, &stores);
  return stores;
}

static bool
ifcvt_block_movable_p (basic_block bb)
{
  edge e;
  edge_iterator ei;
  rtx end = BB_END (bb);

  FOR_EACH_EDGE (e, ei, bb->preds)
    if (e->flags & (EDGE_FALLTHRU | EDGE_COMPLEX))
      return false;
  if (!single_succ_p (bb)
      || (single_succ_edge (bb)->flags & EDGE_COMPLEX)
      || single_succ (bb) == EXIT_BLOCK_PTR
      || !LABEL_P (BB_HEAD (bb)))
    return false;
  if (single_succ_edge (bb)->flags & EDGE_FALLTHRU)
    return !JUMP_P (end);
  return JUMP_P (end) && simplejump_p (end)
	 && NEXT_INSN (end) && BARRIER_P (NEXT_INSN (end));
}

"""
anchor = '/* Determine if a given basic block heads a simple IF-THEN or IF-THEN-ELSE\n   block.'
assert s.count(anchor) == 1, 'ifcvt anchor'
s = s.replace(anchor, helper + anchor, 1)

old = """  next = then_bb;
  if (else_bb && (next = next->next_bb) != else_bb)
    return FALSE;
"""
new = """  next = then_bb;
  ifcvt_moved_else_from = NULL;
  if (else_bb && then_bb->next_bb != else_bb
      && JUMP_P (BB_END (then_bb)) && simplejump_p (BB_END (then_bb))
      && NEXT_INSN (BB_END (then_bb)) && BARRIER_P (NEXT_INSN (BB_END (then_bb)))
      && ifcvt_block_movable_p (else_bb)
      && !ifcvt_block_stores_p (then_bb) && !ifcvt_block_stores_p (else_bb))
    {
      if (single_succ_edge (else_bb)->flags & EDGE_FALLTHRU)
	{
	  basic_block nb = force_nonfallthru (single_succ_edge (else_bb));
	  gcc_assert (!nb);
	}
      ifcvt_moved_else_from = else_bb->prev_bb;
      ifcvt_move_block_after (else_bb, then_bb);
    }
  if (else_bb && (next = next->next_bb) != else_bb)
    return FALSE;
"""
assert s.count(old) == 1, 'ifcvt adjacency'
s = s.replace(old, new, 1)

old2 = """  if (cond_exec_process_if_block (ce_info, TRUE))
    return TRUE;

  if (ce_info->num_multiple_test_blocks)
    {
      cancel_changes (0);

      if (cond_exec_process_if_block (ce_info, FALSE))
	return TRUE;
    }

  return FALSE;
}
"""
new2 = """  if (cond_exec_process_if_block (ce_info, TRUE))
    return TRUE;

  if (ce_info->num_multiple_test_blocks)
    {
      cancel_changes (0);

      if (cond_exec_process_if_block (ce_info, FALSE))
	return TRUE;
    }

  if (ifcvt_moved_else_from)
    ifcvt_move_block_after (else_bb, ifcvt_moved_else_from);
  return FALSE;
}
"""
assert s.count(old2) == 1, 'ifcvt tail'
open(p, 'w').write(s.replace(old2, new2, 1))
PYEOF
	# Under -fno-toplevel-reorder, emit each IPA clone right before its lowest-order caller
	# instead of at the end of the file (lowio pervasive.c/pervasive_clock.c: +47 exact, 0 losses).
	python3 - gcc/cgraphunit.c <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()

helper = """
static vec<cgraph_node_ptr> pending_clones;

static int
first_caller_order (struct cgraph_node *node, struct cgraph_node **first)
{
  struct cgraph_edge *e;
  int best = -1;

  *first = NULL;
  for (e = node->callers; e; e = e->next_caller)
    {
      struct cgraph_node *c = e->caller->global.inlined_to
			      ? e->caller->global.inlined_to : e->caller;
      if (c == node)
	continue;
      if (best < 0 || c->symbol.order < best)
	{
	  best = c->symbol.order;
	  *first = c;
	}
    }
  return best;
}

static void
emit_clones_before (struct cgraph_node *f)
{
  unsigned i;
  struct cgraph_node *c, *first;

  for (i = 0; pending_clones.iterate (i, &c); i++)
    if (c && c->process)
      {
	first_caller_order (c, &first);
	if (first == f)
	  {
	    pending_clones[i] = NULL;
	    emit_clones_before (c);
	    c->process = 0;
	    expand_function (c);
	  }
      }
}

"""
anchor = 'static void\noutput_in_order (void)'
assert s.count(anchor) == 1, 'output_in_order'
s = s.replace(anchor, helper + anchor, 1)

old = """      if (pf->process && !pf->thunk.thunk_p && !pf->alias)
	{
	  i = pf->symbol.order;"""
new = """      if (pf->process && !pf->thunk.thunk_p && !pf->alias)
	{
	  struct cgraph_node *first;
	  if (pf->former_clone_of
	      && first_caller_order (pf, &first) >= 0)
	    {
	      pending_clones.safe_push (pf);
	      continue;
	    }
	  i = pf->symbol.order;"""
assert s.count(old) == 1, 'cgraph fill'
s = s.replace(old, new, 1)

old2 = """	case ORDER_FUNCTION:
	  nodes[i].u.f->process = 0;
	  expand_function (nodes[i].u.f);
	  break;"""
new2 = """	case ORDER_FUNCTION:
	  emit_clones_before (nodes[i].u.f);
	  nodes[i].u.f->process = 0;
	  expand_function (nodes[i].u.f);
	  break;"""
assert s.count(old2) == 1, 'cgraph emit'
s = s.replace(old2, new2, 1)

old3 = """  asm_nodes = NULL;
  free (nodes);
}"""
new3 = """  {
    unsigned j;
    struct cgraph_node *c;
    FOR_EACH_VEC_ELT (pending_clones, j, c)
      if (c && c->process)
	{
	  c->process = 0;
	  expand_function (c);
	}
    pending_clones.release ();
  }
  asm_nodes = NULL;
  free (nodes);
}"""
assert s.count(old3) == 1, 'cgraph tail'
open(p, 'w').write(s.replace(old3, new3, 1))
PYEOF
	# Stack-protector epilogue fail edge probability 6/10000 (matching Sony's __stack_chk_fail
	# block placement in lowio I2cInit, GpioInit, DsiInit, sceI2cMasterTransmit, D1D0A9A4).
	python3 - gcc/function.c <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()
old = """  tmp = get_last_insn ();
  if (JUMP_P (tmp))
    predict_insn_def (tmp, PRED_NORETURN, TAKEN);
"""
new = """  tmp = get_last_insn ();
  if (JUMP_P (tmp))
    add_reg_note (tmp, REG_BR_PROB, GEN_INT (REG_BR_PROB_BASE - 6));
"""
assert s.count(old) == 1, 'ssp epilogue'
open(p, 'w').write(s.replace(old, new, 1))
PYEOF
	# A basic volatile asm with no operands (e.g. asm volatile("dmb sy")) gets a GIMPLE
	# virtual definition while leaving RTL without a memory clobber (lowio 59B7CA34 exact,
	# E9D95643 proven, 0 losses).
	python3 - gcc/tree-ssa-operands.c <<'PYEOF'
import sys
p = sys.argv[1]
s = open(p).read()
old = """  /* Clobber all memory and addressable symbols for asm ("" : : : "memory");  */
  if (gimple_asm_clobbers_memory_p (stmt))
    add_virtual_operand (stmt, opf_def);"""
new = """  /* Clobber all memory and addressable symbols for asm ("" : : : "memory");  */
  if (gimple_asm_clobbers_memory_p (stmt)
      || (gimple_asm_volatile_p (stmt)
	  && gimple_asm_ninputs (stmt) == 0
	  && gimple_asm_noutputs (stmt) == 0
	  && gimple_asm_nclobbers (stmt) == 0))
    add_virtual_operand (stmt, opf_def);"""
assert s.count(old) == 1, 'asm vdef'
open(p, 'w').write(s.replace(old, new, 1))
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
