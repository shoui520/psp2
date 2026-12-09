#!/usr/bin/env python3
"""Parse and emit Texas Instruments bq275xx FlashStream (.bqfs / .dffs) images.

FlashStream is a plain-text sequence of I2C ROM-mode (8-bit address 0x16) commands:
  W: 16 <reg> <bytes...>  -- write register(s)
  C: 16 <reg> <bytes...>  -- compare register(s) against expected values
  X: <ms>                 -- delay in milliseconds

Supported Instruction Flash (IF) and Data Flash (DF) sizes for bq27520:
  IF: 512 rows x 96 bytes (16,384 x 24-bit words = 49,152 bytes; blank word FF FF 3F)
  DF:  32 rows x 32 bytes (1,024 bytes; blank byte FF)

Checksums verified against TI ROM bootloader (cmd 0x05 / cmd 0x08) and row write
checksum (reg 0x64):
  - Row write checksum: 16-bit LE sum of [cmd, (row_bytes...), data...]
  - DF checksum (cmd 0x08): sum(df_bytes) & 0xFFFF (2-byte LE)
  - IF checksum (cmd 0x05): sum(uint24_le(if_words)) & 0xFFFFFFFF (4-byte LE)
"""
from __future__ import annotations

import argparse
from pathlib import Path
import sys

IF_ROWS = 512
IF_ROW_BYTES = 96
IF_TOTAL_BYTES = IF_ROWS * IF_ROW_BYTES
IF_BLANK_WORD = b'\xff\xff\x3f'
IF_BLANK_ROW = IF_BLANK_WORD * (IF_ROW_BYTES // 3)

DF_ROWS = 32
DF_ROW_BYTES = 32
DF_TOTAL_BYTES = DF_ROWS * DF_ROW_BYTES
DF_BLANK_ROW = b'\xff' * DF_ROW_BYTES


def if_checksum(if_data: bytes) -> int:
	"""Compute TI bq27520 32-bit Instruction Flash word sum."""
	if len(if_data) != IF_TOTAL_BYTES:
		raise ValueError(f'expected {IF_TOTAL_BYTES}B IF, got {len(if_data)}B')
	total = 0
	for off in range(0, IF_TOTAL_BYTES, 3):
		w = if_data[off] | (if_data[off + 1] << 8) | (if_data[off + 2] << 16)
		total += w
	return total & 0xFFFFFFFF


def df_checksum(df_data: bytes) -> int:
	"""Compute TI bq27520 16-bit Data Flash byte sum."""
	if len(df_data) != DF_TOTAL_BYTES:
		raise ValueError(f'expected {DF_TOTAL_BYTES}B DF, got {len(df_data)}B')
	return sum(df_data) & 0xFFFF


def parse_flashstream(text: str, verify: bool = True) -> tuple[bytes | None, bytes, dict]:
	"""Parse .bqfs or .dffs text and return (if_bytes_or_None, df_bytes, metadata)."""
	cmd = None
	row = None
	pending_sum = 0
	if_rows: dict[int, bytes] = {}
	df_rows: dict[int, bytes] = {}
	erased_if_all = False
	erased_if_rows: list[int] = []
	erased_df = False
	if_checks: list[int] = []
	df_checks: list[int] = []

	for lineno, raw in enumerate(text.splitlines(), 1):
		line = raw.strip()
		if not line or line.startswith(';'):
			continue
		if line.startswith('X:'):
			continue
		if line.startswith('C: 16 '):
			bs = [int(x, 16) for x in line[6:].split()]
			if not bs:
				continue
			reg, expected = bs[0], bytes(bs[1:])
			if reg == 0x04 and cmd == 0x05 and len(expected) == 4:
				if_checks.append(int.from_bytes(expected, 'little'))
			elif reg == 0x04 and cmd == 0x08 and len(expected) == 2:
				df_checks.append(int.from_bytes(expected, 'little'))
			continue
		if not line.startswith('W: 16 '):
			raise ValueError(f'line {lineno}: unsupported FlashStream record: {line!r}')

		bs = [int(x, 16) for x in line[6:].split()]
		reg, vals = bs[0], bs[1:]
		if reg == 0x00:
			cmd = vals[0]
			pending_sum = sum(vals)
			row = None
			if cmd == 0x04:
				erased_if_all = True
			elif cmd == 0x0C:
				erased_df = True
		elif reg == 0x01:
			pending_sum += sum(vals)
			if cmd == 0x02:
				if len(vals) != 2:
					raise ValueError(f'line {lineno}: expected 2 row bytes for cmd 0x02')
				row = vals[0] | (vals[1] << 8)
			elif cmd == 0x03:
				row = vals[0] | ((vals[1] << 8) if len(vals) > 1 else 0)
				erased_if_rows.append(row)
			elif cmd == 0x0A:
				row = vals[0] | ((vals[1] << 8) if len(vals) > 1 else 0)
		elif reg == 0x04:
			pending_sum += sum(vals)
			if cmd == 0x02:
				if row is None or len(vals) != IF_ROW_BYTES:
					raise ValueError(f'line {lineno}: bad IF row write (row={row}, len={len(vals)})')
				if_rows[row] = bytes(vals)
			elif cmd == 0x0A:
				if row is None or len(vals) != DF_ROW_BYTES:
					raise ValueError(f'line {lineno}: bad DF row write (row={row}, len={len(vals)})')
				df_rows[row] = bytes(vals)
		elif reg == 0x64:
			if len(vals) != 2:
				raise ValueError(f'line {lineno}: expected 2-byte checksum')
			got = vals[0] | (vals[1] << 8)
			if verify and got != (pending_sum & 0xFFFF):
				raise ValueError(
					f'line {lineno}: row checksum mismatch: file=0x{got:04x}, computed=0x{pending_sum & 0xFFFF:04x}'
				)
		else:
			pending_sum += sum(vals)

	has_full_if = erased_if_all or len(if_rows) > 2
	if_bytes = None
	if has_full_if:
		if_buf = bytearray()
		for r in range(IF_ROWS):
			if_buf += if_rows.get(r, IF_BLANK_ROW)
		if_bytes = bytes(if_buf)
		if verify and if_checks:
			expected_full = if_checksum(if_bytes)
			if if_checks[-1] != expected_full:
				raise ValueError(
					f'final IF checksum mismatch: file=0x{if_checks[-1]:08x}, computed=0x{expected_full:08x}'
				)
			if len(if_checks) >= 2:
				partial = IF_BLANK_ROW * 2 + if_bytes[2 * IF_ROW_BYTES:]
				expected_partial = if_checksum(partial)
				if if_checks[0] != expected_partial:
					raise ValueError(
						f'partial IF checksum mismatch: file=0x{if_checks[0]:08x}, '
						f'computed=0x{expected_partial:08x}'
					)
	elif if_rows:
		# .dffs patches only IF rows 0..1 (version/vector table header) alongside DF
		if_buf = bytearray(IF_BLANK_ROW * 2)
		for r in (0, 1):
			if r in if_rows:
				if_buf[r * IF_ROW_BYTES:(r + 1) * IF_ROW_BYTES] = if_rows[r]
		if_bytes = bytes(if_buf)

	df_buf = bytearray()
	for r in range(DF_ROWS):
		df_buf += df_rows.get(r, DF_BLANK_ROW)
	df_bytes = bytes(df_buf)
	if verify and df_checks and df_rows:
		expected_df = df_checksum(df_bytes)
		if df_checks[-1] != expected_df:
			raise ValueError(
				f'DF checksum mismatch: file=0x{df_checks[-1]:04x}, computed=0x{expected_df:04x}'
			)

	meta = {
		'if_rows': len(if_rows),
		'df_rows': len(df_rows),
		'erased_if_all': erased_if_all,
		'erased_if_rows': erased_if_rows,
		'erased_df': erased_df,
		'if_checks': if_checks,
		'df_checks': df_checks,
	}
	return if_bytes, df_bytes, meta


def _fmt_hex(bs: bytes | list[int]) -> str:
	return ' '.join(f'{b:02X}' for b in bs)


def _emit_csum(lines: list[str], total: int) -> None:
	lines.append(f'W: 16 64 {total & 0xFF:02X} {(total >> 8) & 0xFF:02X}')


def emit_bqfs(if_data: bytes, df_data: bytes) -> str:
	"""Emit a full .bqfs FlashStream (erase IF, write IF[2..511], verify partial IF,
	erase DF, write DF[0..31], verify DF, write IF[1], write IF[0], verify full IF)."""
	if len(if_data) != IF_TOTAL_BYTES:
		raise ValueError(f'expected {IF_TOTAL_BYTES}B IF, got {len(if_data)}B')
	if len(df_data) != DF_TOTAL_BYTES:
		raise ValueError(f'expected {DF_TOTAL_BYTES}B DF, got {len(df_data)}B')

	lines: list[str] = []
	# Mass erase IF + DF
	lines.append('W: 16 00 04')
	lines.append('W: 16 04 83 DE')
	_emit_csum(lines, 0x04 + 0x83 + 0xDE)
	lines.append('X: 200')
	lines.append('C: 16 66 00')

	# Write IF rows 2..511 (leaving reset/vector rows 0..1 blank until verified)
	for r in range(2, IF_ROWS):
		chunk = if_data[r * IF_ROW_BYTES:(r + 1) * IF_ROW_BYTES]
		lines.append('W: 16 00 02')
		lines.append(f'W: 16 01 {r & 0xFF:02X} {(r >> 8) & 0xFF:02X}')
		lines.append(f'W: 16 04 {_fmt_hex(chunk)}')
		_emit_csum(lines, 0x02 + (r & 0xFF) + ((r >> 8) & 0xFF) + sum(chunk))
		lines.append('X: 2')
		lines.append('C: 16 66 00')

	# Checksum IF rows 2..511 (rows 0..1 still erased FF FF 3F)
	partial_csum = if_checksum(IF_BLANK_ROW * 2 + if_data[2 * IF_ROW_BYTES:])
	lines.append('W: 16 00 05')
	_emit_csum(lines, 0x05)
	lines.append('X: 170')
	lines.append(f'C: 16 04 {_fmt_hex(partial_csum.to_bytes(4, "little"))}')

	# Erase DF + write DF rows 0..31
	lines.append('W: 16 00 0C')
	lines.append('W: 16 04 83 DE')
	_emit_csum(lines, 0x0C + 0x83 + 0xDE)
	lines.append('X: 200')
	lines.append('C: 16 66 00')
	_emit_df_and_tail(lines, if_data[:2 * IF_ROW_BYTES], df_data, if_checksum(if_data))
	return '\n'.join(lines) + '\n'


def emit_dffs(if_head_rows01: bytes, df_data: bytes, full_if_csum: int | None = None) -> str:
	"""Emit a .dffs Data Flash + IF header (rows 0..1) update stream."""
	if len(if_head_rows01) != 2 * IF_ROW_BYTES:
		raise ValueError(f'expected {2 * IF_ROW_BYTES}B IF rows 0..1, got {len(if_head_rows01)}B')
	if len(df_data) != DF_TOTAL_BYTES:
		raise ValueError(f'expected {DF_TOTAL_BYTES}B DF, got {len(df_data)}B')

	lines: list[str] = []
	lines.append('W: 16 00 03')
	lines.append('W: 16 01 00 00')
	_emit_csum(lines, 0x03)
	lines.append('X: 20')
	lines.append('C: 16 66 00')

	lines.append('W: 16 00 0C')
	lines.append('W: 16 04 83 DE')
	_emit_csum(lines, 0x0C + 0x83 + 0xDE)
	lines.append('X: 200')
	lines.append('C: 16 66 00')

	_emit_df_and_tail(lines, if_head_rows01, df_data, full_if_csum)
	return '\n'.join(lines) + '\n'


def _emit_df_and_tail(lines: list[str], if_head_rows01: bytes, df_data: bytes, full_if_csum: int | None) -> None:
	for r in range(DF_ROWS):
		chunk = df_data[r * DF_ROW_BYTES:(r + 1) * DF_ROW_BYTES]
		lines.append('W: 16 00 0A')
		lines.append(f'W: 16 01 {r:02X} 00')
		lines.append(f'W: 16 04 {_fmt_hex(chunk)}')
		_emit_csum(lines, 0x0A + r + sum(chunk))
		lines.append('X: 2')
		lines.append('C: 16 66 00')

	df_csum = df_checksum(df_data)
	lines.append('W: 16 00 08')
	_emit_csum(lines, 0x08)
	lines.append('X: 2')
	lines.append(f'C: 16 04 {_fmt_hex(df_csum.to_bytes(2, "little"))}')

	for r in (1, 0):
		chunk = if_head_rows01[r * IF_ROW_BYTES:(r + 1) * IF_ROW_BYTES]
		lines.append('W: 16 00 02')
		lines.append(f'W: 16 01 {r:02X} 00')
		lines.append(f'W: 16 04 {_fmt_hex(chunk)}')
		_emit_csum(lines, 0x02 + r + sum(chunk))
		lines.append('X: 2')
		lines.append('C: 16 66 00')

	if full_if_csum is not None:
		lines.append('W: 16 00 05')
		_emit_csum(lines, 0x05)
		lines.append('X: 170')
		lines.append(f'C: 16 04 {_fmt_hex(full_if_csum.to_bytes(4, "little"))}')


def main(argv: list[str] | None = None) -> int:
	ap = argparse.ArgumentParser(description='TI bq275xx .bqfs/.dffs FlashStream packer and unpacker.')
	sub = ap.add_subparsers(dest='cmd', required=True)

	p_unp = sub.add_parser('unpack', help='Unpack a .bqfs or .dffs into raw IF/DF binaries.')
	p_unp.add_argument('input', type=Path)
	p_unp.add_argument('--if-out', type=Path, help='Output path for Instruction Flash (.bin)')
	p_unp.add_argument('--df-out', type=Path, help='Output path for Data Flash (.bin)')
	p_unp.add_argument('--no-verify', action='store_true')

	p_pk = sub.add_parser('pack', help='Pack IF + DF binaries into a .bqfs FlashStream.')
	p_pk.add_argument('--if', dest='if_in', type=Path, required=True)
	p_pk.add_argument('--df', dest='df_in', type=Path, required=True)
	p_pk.add_argument('--out', type=Path, required=True)

	p_df = sub.add_parser('pack-df', help='Pack DF binary + IF rows 0..1 into a .dffs FlashStream.')
	p_df.add_argument('--if', dest='if_in', type=Path, required=True, help='Full IF or 192B rows 0..1 binary')
	p_df.add_argument('--df', dest='df_in', type=Path, required=True)
	p_df.add_argument('--out', type=Path, required=True)

	args = ap.parse_args(argv)
	if args.cmd == 'unpack':
		if_bytes, df_bytes, meta = parse_flashstream(args.input.read_text(), verify=not args.no_verify)
		if args.if_out:
			if if_bytes is None:
				raise SystemExit(f'{args.input}: no Instruction Flash data present')
			args.if_out.parent.mkdir(parents=True, exist_ok=True)
			args.if_out.write_bytes(if_bytes)
		if args.df_out:
			args.df_out.parent.mkdir(parents=True, exist_ok=True)
			args.df_out.write_bytes(df_bytes)
		if_csum = if_checksum(if_bytes) if (if_bytes and len(if_bytes) == IF_TOTAL_BYTES) else None
		df_csum = df_checksum(df_bytes)
		print(
			f'{args.input.name}: if_rows={meta["if_rows"]} df_rows={meta["df_rows"]} '
			f'df_csum=0x{df_csum:04x}' + (f' if_csum=0x{if_csum:08x}' if if_csum is not None else '')
		)
		return 0

	if args.cmd == 'pack':
		if_data = args.if_in.read_bytes()
		df_data = args.df_in.read_bytes()
		out = emit_bqfs(if_data, df_data)
		args.out.parent.mkdir(parents=True, exist_ok=True)
		with args.out.open('w', encoding='utf-8', newline='\r\n') as fp:
			fp.write(out)
		return 0

	if args.cmd == 'pack-df':
		if_raw = args.if_in.read_bytes()
		df_data = args.df_in.read_bytes()
		if len(if_raw) == IF_TOTAL_BYTES:
			out = emit_dffs(if_raw[:2 * IF_ROW_BYTES], df_data, if_checksum(if_raw))
		elif len(if_raw) == 2 * IF_ROW_BYTES:
			out = emit_dffs(if_raw, df_data, None)
		else:
			raise SystemExit(f'--if must be {IF_TOTAL_BYTES}B or {2 * IF_ROW_BYTES}B, got {len(if_raw)}B')
		args.out.parent.mkdir(parents=True, exist_ok=True)
		with args.out.open('w', encoding='utf-8', newline='\r\n') as fp:
			fp.write(out)
		return 0

	return 2


if __name__ == '__main__':
	raise SystemExit(main())
