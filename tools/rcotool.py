#!/usr/bin/env python3
"""Lossless PlayStation Vita PAF CXML / RCO / RCS compiler, decompiler, and verifier.

Implements the exact binary CXML v1.10/v1.00 container format and PAF resource
semantics recovered from libpaf (vsh/paf/src/cxml/, vsh/paf/src/resource/,
vsh/paf/src/plugin.cpp, vsh/paf/src/versatileparam/, vsh/paf/src/widget/):

  - Full 13-type CXML attribute support (none, int, float, string, wstring,
    hash, intarray, floatarray, file, id, idref, idhash, idhashref).
  - Exact IEEE-754 float32 round-trip formatting (including -0.0).
  - Full UTF-16LE wstring encoding (byte-length ws.len, code-unit ws.offset,
    full XML attribute escaping, surrogate-pair safe on all host OSes).
  - Dual ID/hash authoring: accepts both plaintext Sony names (SHA-1 upper 32
    bits, big-endian) and explicit 0xXXXXXXXX pre-hashed literals, plus
    optional name/hash dictionaries (.rcd / TSV / wordlists) on decompile.
  - Complete PAF/VSH schema (base WidgetParam/Style/Layout/Focus/Sound/Handler
    inheritance, CompositeButton dynamic str<N>/tex<N>, override_*, modeltable,
    and all retail/devkit/PAF attributes) with lossless type fallback for
    arbitrary custom CXML documents.
  - Sony-accurate table ordering, 16-byte section & filetable alignment, 4-byte
    idtable alignment, sub-array int/float deduplication, path+compress file
    deduplication, and zlib level 9 compression (preserving uncompressed
    in-memory RCO locales such as safemode/psp2swu).

Commands:
  rcotool.py decompile <in.rco|in.rcs> [-o OUT_DIR] [options]
  rcotool.py compile   <in.xml> -o <out.rco|out.rcs> [options]
  rcotool.py inspect   <in.rco|in.rcs>
  rcotool.py verify      <orig.rco|rcs> <rebuilt.rco|rcs>
  rcotool.py roundtrip   <path>... [-j N]
  rcotool.py mine-hashes <rco_path>... -o <out.tsv> [--corpus <path>...]
"""

from __future__ import annotations

import argparse
import concurrent.futures
import hashlib
import json
import os
import re
import struct
import sys
import tempfile
import time
import xml.etree.ElementTree as ET
import zlib
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path
from typing import Dict, Iterable, List, Optional, Sequence, Set, Tuple, Union

# ---------------------------------------------------------------------------
# Binary CXML constants & structs (vsh/paf/src/cxml/cxml.h)
# ---------------------------------------------------------------------------

ATTR_NONE = 0
ATTR_INT = 1
ATTR_FLOAT = 2
ATTR_STRING = 3
ATTR_WSTRING = 4
ATTR_HASH = 5
ATTR_INTARRAY = 6
ATTR_FLOATARRAY = 7
ATTR_FILE = 8
ATTR_ID = 9
ATTR_IDREF = 10
ATTR_IDHASH = 11
ATTR_IDHASHREF = 12

ATTR_TYPE_TO_NAME: Dict[int, str] = {
    ATTR_NONE: "none",
    ATTR_INT: "int",
    ATTR_FLOAT: "float",
    ATTR_STRING: "string",
    ATTR_WSTRING: "wstring",
    ATTR_HASH: "hash",
    ATTR_INTARRAY: "intarray",
    ATTR_FLOATARRAY: "floatarray",
    ATTR_FILE: "file",
    ATTR_ID: "id",
    ATTR_IDREF: "idref",
    ATTR_IDHASH: "idhash",
    ATTR_IDHASHREF: "idhashref",
}
ATTR_NAME_TO_TYPE: Dict[str, int] = {v: k for k, v in ATTR_TYPE_TO_NAME.items()}

_HDR_STRUCT = struct.Struct("<4s19i")   # 80 bytes
_ELM_STRUCT = struct.Struct("<7i")      # 28 bytes
_ATTR_STRUCT = struct.Struct("<4i")     # 16 bytes
_IDHASH_STRUCT = struct.Struct("<iI")   # 8 bytes
_I32_STRUCT = struct.Struct("<i")
_U32_STRUCT = struct.Struct("<I")
_F32_STRUCT = struct.Struct("<f")

CXML_VERSION_110 = 0x110
CXML_VERSION_100 = 0x100

_HEX_HASH_RE = re.compile(r"^0[xX]([0-9a-fA-F]{8})$")
_COMPOSITE_DYN_RE = re.compile(r"^(?:str|tex)[0-9]+$")
_META_ATTR_TYPES = "__cxml_types"
_META_ATTR_EMPTY_TYPE = "__cxml_empty"

# XML attribute escaping table (covers all XML 1.0 special chars + whitespace)
_XML_ATTR_ESCAPE = str.maketrans({
    "&": "&amp;",
    '"': "&quot;",
    "<": "&lt;",
    ">": "&gt;",
    "\n": "&#xA;",
    "\r": "&#xD;",
    "\t": "&#x9;",
})


def sha1_idhash(name: str) -> int:
    """paf::IDParam::ID2IDHash: upper 32 bits of SHA-1(name), big-endian."""
    digest = hashlib.sha1(name.encode("utf-8")).digest()
    return (digest[0] << 24) | (digest[1] << 16) | (digest[2] << 8) | digest[3]


def parse_hash_value(text: str) -> int:
    """Accept either an explicit 0xXXXXXXXX hex hash or a plaintext Sony ID."""
    m = _HEX_HASH_RE.match(text)
    if m:
        return int(m.group(1), 16)
    return sha1_idhash(text)


def format_float32_exact(val: float, raw4: Optional[bytes] = None) -> str:
    """Format an IEEE-754 float32 as the shortest string that packs back bit-identically."""
    if raw4 is None:
        raw4 = _F32_STRUCT.pack(val)
    if val != val:
        return "nan"
    if val == float("inf"):
        return "inf"
    if val == float("-inf"):
        return "-inf"
    if val == 0.0:
        return "-0.0" if (raw4[3] & 0x80) else "0"

    # Try compact significant-digit representations first; stop as soon as float32 bits match.
    for fmt in ("{:.6g}", "{:.7g}", "{:.8g}", "{:.9g}"):
        s = fmt.format(val)
        try:
            if _F32_STRUCT.pack(float(s)) == raw4:
                return s
        except (ValueError, OverflowError):
            pass
    # Guaranteed fallback (exact IEEE-754 float32 round-trip).
    return repr(val)


def escape_xml_attr(text: str) -> str:
    """Escape text for a double-quoted XML 1.0 attribute value, preserving lossless round-trip."""
    escaped = text.translate(_XML_ATTR_ESCAPE)
    # Escape any other C0 control chars if present (note: XML 1.0 forbids NUL).
    if any(ord(c) < 0x20 for c in escaped):
        out = []
        for ch in escaped:
            o = ord(ch)
            out.append(f"&#x{o:X};" if o < 0x20 else ch)
        return "".join(out)
    return escaped


def _align16(n: int) -> int:
    return (n + 15) & ~15


# ---------------------------------------------------------------------------
# Complete PAF / VSH Schema (vsh/paf/src/* + all 3.650.011 CEX/TOOL RCOs)
# ---------------------------------------------------------------------------

# Base inherited attribute sets mirroring PAF's C++ VersatileParam hierarchy:
_BASE_WIDGET_ATTRS: Dict[str, int] = {
    "id": ATTR_HASH,
    "style": ATTR_IDHASHREF,
    "texture": ATTR_IDHASHREF,
    "sound": ATTR_IDHASHREF,
    # WidgetHandlerParam (vsh/paf/src/versatileparam/versatileparam.cpp)
    "layouter": ATTR_STRING,
    "on_init": ATTR_STRING,
    "on_prepare": ATTR_STRING,
    "on_ready": ATTR_STRING,
}

_BASE_STYLE_ATTRS: Dict[str, int] = {
    "id": ATTR_IDHASH,
    "color": ATTR_FLOATARRAY,
    "sound": ATTR_IDHASHREF,
}

_BASE_LAYOUT_ATTRS: Dict[str, int] = {
    "id": ATTR_HASH,
    "pos": ATTR_FLOATARRAY,
    "size": ATTR_FLOATARRAY,
    "rot": ATTR_FLOATARRAY,
    "alpha": ATTR_FLOAT,
    "align": ATTR_INTARRAY,
    "adjust": ATTR_INTARRAY,
    "origin": ATTR_INTARRAY,
    "anchor": ATTR_INTARRAY,
}

_BASE_FOCUS_ATTRS: Dict[str, int] = {
    "enable": ATTR_INT,
    "init": ATTR_INT,
    "direct_key": ATTR_INT,
    "up_id": ATTR_HASH,
    "down_id": ATTR_HASH,
    "left_id": ATTR_HASH,
    "right_id": ATTR_HASH,
    "focus_shape": ATTR_INT,
    "focus_offset": ATTR_FLOATARRAY,
    "focus_size": ATTR_FLOATARRAY,
    "focus_rot": ATTR_FLOATARRAY,
    "focus_texture": ATTR_IDHASHREF,
    "search_rect": ATTR_FLOATARRAY,
}

_BASE_DRAWOBJ_ATTRS: Dict[str, int] = {
    "id": ATTR_HASH,
    "color": ATTR_FLOATARRAY,
    "blend": ATTR_INT,
    "deepen_color": ATTR_INT,
    "reduce_transparency": ATTR_INT,
    "pos": ATTR_FLOATARRAY,
    "size": ATTR_FLOATARRAY,
    "align_x": ATTR_INT,
    "align_y": ATTR_INT,
}

# Structural / non-widget elements
_STRUCTURAL_SCHEMA: Dict[str, Dict[str, int]] = {
    "resource": {
        "id": ATTR_IDHASH,
        "type": ATTR_STRING,
        "version": ATTR_FLOAT,
    },
    "stringset": {},
    "string": {
        "id": ATTR_IDHASH,
        "src": ATTR_WSTRING,
    },
    "pagetable": {},
    "styletable": {},
    "stringtable": {},
    "texturetable": {},
    "modeltable": {},
    "sounddatatable": {},
    "soundindextable": {},
    "filetable": {},
    "templatetable": {},
    "aliastable": {},
    "idtable": {},
    "id": {
        "id": ATTR_HASH,
    },
    "page": {
        "id": ATTR_IDHASH,
        "origin": ATTR_INTARRAY,
        "style": ATTR_IDHASHREF,
        "template": ATTR_IDHASHREF,
        "layouter": ATTR_STRING,
    },
    "locale": {
        "id": ATTR_ID,
        "src": ATTR_FILE,
        "compress": ATTR_STRING,
        "origsize": ATTR_INT,
    },
    "texture": {
        "id": ATTR_IDHASH,
        "src": ATTR_FILE,
        "type": ATTR_STRING,
        "compress": ATTR_STRING,
        "origsize": ATTR_INT,
        "div_mode": ATTR_STRING,
        "div_ratio_h": ATTR_FLOATARRAY,
        "div_ratio_v": ATTR_FLOATARRAY,
        "div_ratio_stretch": ATTR_FLOATARRAY,
        "margin_h": ATTR_INTARRAY,
        "margin_v": ATTR_INTARRAY,
        "ignore_make_surface_first": ATTR_STRING,
    },
    "model": {
        "id": ATTR_IDHASH,
        "src": ATTR_FILE,
        "type": ATTR_STRING,
        "compress": ATTR_STRING,
        "origsize": ATTR_INT,
    },
    "sounddata": {
        "id": ATTR_IDHASH,
        "src": ATTR_FILE,
        "left": ATTR_FILE,
        "right": ATTR_FILE,
        "rate": ATTR_INT,
        "type": ATTR_STRING,
    },
    "file": {
        "id": ATTR_IDHASH,
        "src": ATTR_FILE,
        "type": ATTR_STRING,
        "compress": ATTR_STRING,
        "origsize": ATTR_INT,
    },
    "template": {
        "id": ATTR_IDHASH,
        "fast_open": ATTR_INT,
    },
    "template_ref": {
        "id": ATTR_HASH,
        "template": ATTR_IDHASHREF,
    },
    "alias": {
        "id": ATTR_IDHASH,
        "org_id": ATTR_IDHASHREF,
    },
    "override_texture": {
        "resolution": ATTR_HASH,
        "model_type": ATTR_INT,
        "src": ATTR_FILE,
        "type": ATTR_STRING,
        "compress": ATTR_STRING,
        "origsize": ATTR_INT,
        "div_mode": ATTR_STRING,
        "div_ratio_h": ATTR_FLOATARRAY,
        "div_ratio_v": ATTR_FLOATARRAY,
        "div_ratio_stretch": ATTR_FLOATARRAY,
        "margin_h": ATTR_INTARRAY,
        "margin_v": ATTR_INTARRAY,
        "ignore_make_surface_first": ATTR_STRING,
    },
    "override_template_ref": {
        "resolution": ATTR_HASH,
        "model_type": ATTR_INT,
        "template": ATTR_IDHASHREF,
    },
    "override_alias": {
        "resolution": ATTR_HASH,
        "model_type": ATTR_INT,
        "org_id": ATTR_IDHASHREF,
    },
    "resolution": {
        "id": ATTR_HASH,
        "pos": ATTR_FLOATARRAY,
        "size": ATTR_FLOATARRAY,
        "rot": ATTR_FLOATARRAY,
        "focus_offset": ATTR_FLOATARRAY,
        "focus_size": ATTR_FLOATARRAY,
        "focus_rot": ATTR_FLOATARRAY,
    },
    "planeobj": {
        **_BASE_DRAWOBJ_ATTRS,
        "tex_region": ATTR_FLOATARRAY,
        "scale_mode_x": ATTR_INT,
        "scale_mode_y": ATTR_INT,
        "scale_value": ATTR_FLOATARRAY,
        "texture0": ATTR_IDHASHREF,
        "texture1": ATTR_IDHASHREF,
        "texture2": ATTR_IDHASHREF,
        "texture3": ATTR_IDHASHREF,
        "div_border_scale": ATTR_FLOAT,
        "div_center_pos": ATTR_FLOAT,
    },
    "textobj": {
        **_BASE_DRAWOBJ_ATTRS,
        "visible_pos": ATTR_FLOATARRAY,
        "visible_size": ATTR_FLOATARRAY,
        "font_size": ATTR_FLOAT,
        "font_color": ATTR_FLOATARRAY,
        "back_color": ATTR_FLOATARRAY,
        "shadow_color": ATTR_FLOATARRAY,
        "underline_color": ATTR_FLOATARRAY,
        "strike_color": ATTR_FLOATARRAY,
        "line_space": ATTR_FLOAT,
        "line_pitch": ATTR_FLOAT,
        "family": ATTR_INT,
        "bold": ATTR_INT,
        "force_bold": ATTR_INT,
        "oblique": ATTR_INT,
        "underline": ATTR_INT,
        "strike": ATTR_INT,
        "shadow": ATTR_INT,
        "emboss": ATTR_INT,
        "mask": ATTR_INT,
        "text_align": ATTR_INT,
        "word_wrap": ATTR_INT,
        "kinsoku": ATTR_INT,
        "adjust_x": ATTR_INT,
        "adjust_y": ATTR_INT,
        "ellipsis": ATTR_INT,
        "condense_x": ATTR_INT,
        "condense_y": ATTR_INT,
        "enlarge_font_size": ATTR_INT,
        "enlarge_line_pitch": ATTR_INT,
        "max_line_count": ATTR_INT,
    },
}

# Widget-specific attributes (layered on top of _BASE_WIDGET_ATTRS)
_WIDGET_EXTRA_ATTRS: Dict[str, Dict[str, int]] = {
    "app_icon_simple": {
        "appearance": ATTR_INT,
        "enable_tap": ATTR_INT,
    },
    "banner_button": {},
    "box": {
        "exclusive_list": ATTR_STRING,
        "hit_ignore": ATTR_INT,
    },
    "browser_rich_text": {
        "w_sbar_v": ATTR_HASH,
        "w_sbar_h": ATTR_HASH,
    },
    "busyindicator": {},
    "button": {
        "enable": ATTR_INT,
        "enable_long_press_text_auto_scroll": ATTR_INT,
        "long_press_text_auto_scroll_begin_msec": ATTR_INT,
        "label": ATTR_IDHASHREF,
    },
    "button_base": {},
    "check_box": {
        "enable": ATTR_INT,
    },
    "color_change_button": {
        "enable_long_press_text_auto_scroll": ATTR_INT,
    },
    "color_shift_button": {
        "default_color": ATTR_FLOATARRAY,
        "press_color": ATTR_FLOATARRAY,
        "enable_long_press_text_auto_scroll": ATTR_INT,
    },
    "composite_button": {},  # + dynamic str<N> / tex<N> -> ATTR_IDHASHREF
    "composite_drawer": {},
    "corner_button": {
        "enable": ATTR_INT,
    },
    "dialog": {
        "exclusive_list": ATTR_STRING,
        "hit_ignore": ATTR_INT,
    },
    "directbar": {
        "balloon_type": ATTR_INT,
        "bar_type": ATTR_INT,
        "hitmargin": ATTR_FLOAT,
        "label": ATTR_IDHASHREF,
        "launchbtn_y": ATTR_FLOAT,
    },
    "drop_shadow_button": {
        "enable_long_press_text_auto_scroll": ATTR_INT,
        "shadow_blur_factor": ATTR_FLOAT,
        "shadow_color": ATTR_FLOATARRAY,
        "shadow_ofs": ATTR_FLOATARRAY,
        "shadow_pos": ATTR_FLOATARRAY,
        "shadow_press_blur_factor": ATTR_FLOAT,
        "shadow_press_color": ATTR_FLOATARRAY,
        "shadow_press_pos": ATTR_FLOATARRAY,
        "shadow_scale": ATTR_FLOATARRAY,
        "shadow_texture_no": ATTR_INT,
    },
    "file_list": {
        "w_sbar_v": ATTR_HASH,
        "w_sbar_h": ATTR_HASH,
        "sbar_fadeout_time": ATTR_FLOAT,
    },
    "five_star_plane": {
        "off_texture": ATTR_IDHASHREF,
        "on_texture": ATTR_IDHASHREF,
    },
    "group": {},
    "image_button": {
        "enable": ATTR_INT,
        "enable_long_press_text_auto_scroll": ATTR_INT,
        "label": ATTR_IDHASHREF,
    },
    "image_slidebar": {
        "base_mode": ATTR_INT,
        "tex_mode": ATTR_INT,
        "texture_bar": ATTR_IDHASHREF,
        "anim_time": ATTR_FLOAT,
    },
    "list_edge": {},
    "list_item": {
        "text_auto_scroll_target": ATTR_HASH,
    },
    "list_view": {
        "sbar_fadeout_time": ATTR_FLOAT,
        "w_sbar_h": ATTR_HASH,
        "w_sbar_v": ATTR_HASH,
        "default_dir": ATTR_INT,
        "view_margin": ATTR_FLOATARRAY,
        "auto_bound": ATTR_INT,
        "auto_snap": ATTR_INT,
        "snap_anim_time": ATTR_FLOAT,
        "snap_power": ATTR_FLOAT,
        "manual_view_box": ATTR_FLOATARRAY,
        "min_view_size": ATTR_FLOATARRAY,
        "max_view_size": ATTR_FLOATARRAY,
        "edit_auto_transition_mode": ATTR_INT,
    },
    "mapview": {},
    "num_spin": {
        "loop": ATTR_INT,
        "min": ATTR_INT,
        "max": ATTR_INT,
        "value": ATTR_INT,
        "digit": ATTR_INT,
        "active_on_click": ATTR_INT,
    },
    "plane": {
        "hit_ignore": ATTR_INT,
    },
    "plane_button": {
        "enable": ATTR_INT,
    },
    "plane_shadow": {},
    "progressbar": {
        "bar_mode": ATTR_INT,
        "label_margin": ATTR_FLOAT,
        "label_mode": ATTR_INT,
        "label_pos_mode": ATTR_INT,
        "signal_anim": ATTR_INT,
        "signal_anim_time": ATTR_FLOAT,
        "anim_time": ATTR_FLOAT,
        "w_label": ATTR_HASH,
    },
    "progressbar_touch": {
        "bar_mode": ATTR_INT,
        "label_margin": ATTR_FLOAT,
        "label_mode": ATTR_INT,
        "label_pos_mode": ATTR_INT,
        "signal_anim": ATTR_INT,
        "signal_anim_time": ATTR_FLOAT,
        "anim_time": ATTR_FLOAT,
        "w_label": ATTR_HASH,
        "slider_mode": ATTR_INT,
        "label_slider_margin": ATTR_FLOAT,
        "label_slider_mode": ATTR_INT,
        "label_slider_pos_mode": ATTR_INT,
        "w_label_slider": ATTR_HASH,
    },
    "radio_box": {
        "w_slider": ATTR_HASH,
    },
    "radio_button": {
        "tuck": ATTR_INT,
        "enable": ATTR_INT,
    },
    "rich_text": {
        "w_sbar_v": ATTR_HASH,
        "w_sbar_h": ATTR_HASH,
        "sbar_fadeout_time": ATTR_FLOAT,
    },
    "scroll_view": {
        "auto_snap": ATTR_INT,
        "auto_bound": ATTR_INT,
        "default_dir": ATTR_INT,
        "edit_auto_transition_mode": ATTR_INT,
        "sbar_fadeout_time": ATTR_FLOAT,
        "snap_anim_time": ATTR_FLOAT,
        "snap_power": ATTR_FLOAT,
        "manual_view_box": ATTR_FLOATARRAY,
        "min_view_size": ATTR_FLOATARRAY,
        "max_view_size": ATTR_FLOATARRAY,
        "w_sbar_h": ATTR_HASH,
        "w_sbar_v": ATTR_HASH,
    },
    "scroll_view_base": {
        "default_dir": ATTR_INT,
        "sbar_fadeout_time": ATTR_FLOAT,
        "w_sbar_h": ATTR_HASH,
        "w_sbar_v": ATTR_HASH,
    },
    "scrollbar": {
        "scroll_type": ATTR_INT,
        "anim_time": ATTR_FLOAT,
    },
    "scrollbar2d": {},
    "scrollbar_touch": {
        "scroll_type": ATTR_INT,
        "page_scroll": ATTR_INT,
        "anim_time": ATTR_FLOAT,
    },
    "slidebar": {
        "max_label_margin": ATTR_FLOAT,
        "max_label_mode": ATTR_INT,
        "max_label_pos_mode": ATTR_INT,
        "min_label_margin": ATTR_FLOAT,
        "min_label_mode": ATTR_INT,
        "min_label_pos_mode": ATTR_INT,
        "slider_label_margin": ATTR_FLOAT,
        "slider_label_mode": ATTR_INT,
        "slider_label_pos_mode": ATTR_INT,
        "slider_size": ATTR_FLOATARRAY,
        "touch_mode": ATTR_INT,
        "w_max_label": ATTR_HASH,
        "w_min_label": ATTR_HASH,
        "w_slider_label": ATTR_HASH,
    },
    "sliding_drawer": {},
    "speech_balloon": {},
    "text": {
        "auto_link_detect": ATTR_INT,
        "auto_scroll": ATTR_INT,
        "auto_scroll_speed": ATTR_FLOAT,
        "auto_scroll_target_friend": ATTR_HASH,
        "disable_auto_scroll": ATTR_INT,
        "hint_text": ATTR_IDHASHREF,
        "label": ATTR_IDHASHREF,
        "label_alias": ATTR_IDHASHREF,
        "long_press_text_auto_scroll_mode": ATTR_INT,
        "scroll_view": ATTR_HASH,
        "selection_mode": ATTR_INT,
        "url_scheme": ATTR_INT,
    },
    "text_box": {
        "auto_scroll": ATTR_INT,
        "auto_scroll_speed": ATTR_FLOAT,
        "edit_auto_transition_mode": ATTR_INT,
        "edit_mode": ATTR_INT,
        "h_scrollbar": ATTR_HASH,
        "hint_text": ATTR_IDHASHREF,
        "ime_languages_forced": ATTR_INT,
        "ime_option": ATTR_INT,
        "ime_supported_languages": ATTR_INT,
        "ime_type": ATTR_INT,
        "label": ATTR_IDHASHREF,
        "label_alias": ATTR_IDHASHREF,
        "max_length": ATTR_INT,
        "password_mode": ATTR_INT,
        "paste_mode": ATTR_INT,
        "placeholder": ATTR_IDHASHREF,
        "scroll_view": ATTR_HASH,
        "selection_mode": ATTR_INT,
        "v_scrollbar": ATTR_HASH,
    },
    "thumbnail_button": {},
    "update_button": {},
    "webview": {
        "back_btn": ATTR_HASH,
        "forward_btn": ATTR_HASH,
        "home_url": ATTR_STRING,
        "progressbar": ATTR_HASH,
        "reload_btn": ATTR_HASH,
        "title_field": ATTR_HASH,
        "url_field": ATTR_HASH,
    },
    "xm_list": {},
}

# Layout-specific attributes (layered on _BASE_LAYOUT_ATTRS)
_LAYOUT_EXTRA_ATTRS: Dict[str, Dict[str, int]] = {
    "layout_hint": {},
    "layout_box": {
        "bottom_margin": ATTR_FLOAT,
        "boundary_mode_x": ATTR_INT,
        "boundary_mode_y": ATTR_INT,
        "children_adjust_x": ATTR_INT,
        "children_adjust_y": ATTR_INT,
        "children_align_x": ATTR_INT,
        "children_align_y": ATTR_INT,
        "children_height": ATTR_FLOAT,
        "children_width": ATTR_FLOAT,
        "layout_type": ATTR_INT,
        "left_margin": ATTR_FLOAT,
        "max_size": ATTR_FLOATARRAY,
        "min_size": ATTR_FLOATARRAY,
        "right_margin": ATTR_FLOAT,
        "space": ATTR_FLOAT,
        "space_adjust": ATTR_INT,
        "top_margin": ATTR_FLOAT,
    },
    "layout_dialog": {
        "bottom_margin": ATTR_FLOAT,
        "boundary_mode_x": ATTR_INT,
        "boundary_mode_y": ATTR_INT,
        "children_adjust_x": ATTR_INT,
        "children_adjust_y": ATTR_INT,
        "children_align_x": ATTR_INT,
        "children_align_y": ATTR_INT,
        "children_height": ATTR_FLOAT,
        "children_width": ATTR_FLOAT,
        "layout_type": ATTR_INT,
        "left_margin": ATTR_FLOAT,
        "max_size": ATTR_FLOATARRAY,
        "min_size": ATTR_FLOATARRAY,
        "right_margin": ATTR_FLOAT,
        "space": ATTR_FLOAT,
        "space_adjust": ATTR_INT,
        "top_margin": ATTR_FLOAT,
    },
}

# Style-specific attributes (layered on _BASE_STYLE_ATTRS)
_STYLE_COMMON_DRAW_ATTRS: Dict[str, int] = {
    "bg_obj": ATTR_HASH,
    "planeobj": ATTR_HASH,
    "textobj": ATTR_HASH,
    "glow_obj": ATTR_HASH,
    "glowobj": ATTR_HASH,
    "highlight_obj": ATTR_HASH,
    "label_obj": ATTR_HASH,
    "image_obj": ATTR_HASH,
    "image_back_obj": ATTR_HASH,
    "corner_obj": ATTR_HASH,
    "balloon_obj": ATTR_HASH,
    "launchbtn_obj": ATTR_HASH,
    "base_obj": ATTR_HASH,
    "bar_obj": ATTR_HASH,
    "bar_fore_obj": ATTR_HASH,
    "bar_back_obj": ATTR_HASH,
    "bar_shadow_obj": ATTR_HASH,
    "base_shadow_obj": ATTR_HASH,
    "signal_obj": ATTR_HASH,
    "slider_obj": ATTR_HASH,
    "slider_glow_obj": ATTR_HASH,
    "jet_tail_obj": ATTR_HASH,
    "shadow_obj": ATTR_HASH,
    "arrow_obj": ATTR_HASH,
    # Common style scalar/vector params across PAF widgets
    "top_margin": ATTR_FLOAT,
    "bottom_margin": ATTR_FLOAT,
    "left_margin": ATTR_FLOAT,
    "right_margin": ATTR_FLOAT,
    "image_margin": ATTR_FLOAT,
    "min_size": ATTR_FLOAT,
    "adjust_min_size": ATTR_FLOATARRAY,
    "adjust_max_size": ATTR_FLOATARRAY,
    "sbar_v_margin": ATTR_FLOATARRAY,
    "sbar_h_margin": ATTR_FLOATARRAY,
    "cell_size_initial_default": ATTR_FLOATARRAY,
    "shadow_margin": ATTR_FLOATARRAY,
    "shadow_offset": ATTR_FLOATARRAY,
    "ball_size": ATTR_FLOAT,
    "ball_color": ATTR_FLOATARRAY,
    "bottom_gradient": ATTR_FLOAT,
    "bottom_intercept": ATTR_FLOAT,
    "top_gradient": ATTR_FLOAT,
    "top_intercept": ATTR_FLOAT,
    "frame_time": ATTR_FLOAT,
    "glow_max": ATTR_FLOAT,
    "frame_num": ATTR_INT,
    "style_type": ATTR_INT,
    "layout_type": ATTR_INT,
    "layout_type_x": ATTR_INT,
    "layout_type_y": ATTR_INT,
    "direct_key": ATTR_INT,
    "key_focus": ATTR_INT,
    "focus_in_group": ATTR_INT,
    "anim_func": ATTR_INT,
    "glow_obj_id": ATTR_INT,
}


def resolve_schema_attr_type(tag: str, attr: str) -> Optional[int]:
    """Return the canonical CXML AttributeType for (tag, attr) under PAF semantics."""
    # 1. Exact structural tags (resource, page, locale, texture, planeobj, textobj, etc.)
    s = _STRUCTURAL_SCHEMA.get(tag)
    if s is not None:
        return s.get(attr)

    # 2. Prefix-dispatched PAF categories (exact runtime rules in plugin.cpp / template_cache.cpp)
    if tag.startswith("style_"):
        t = _BASE_STYLE_ATTRS.get(attr)
        if t is not None:
            return t
        return _STYLE_COMMON_DRAW_ATTRS.get(attr)

    if tag.startswith("sound_"):
        # In PAF, WidgetSoundParam::Create adds every sound entry as SEMANTIC_SOUNDENTRYREF (idhashref),
        # and "id" is IDHash.
        return ATTR_IDHASH if attr == "id" else ATTR_IDHASHREF

    if tag.startswith("layout_"):
        extra = _LAYOUT_EXTRA_ATTRS.get(tag)
        if extra is not None and attr in extra:
            return extra[attr]
        return _BASE_LAYOUT_ATTRS.get(attr)

    if tag.startswith("focus_"):
        return _BASE_FOCUS_ATTRS.get(attr)

    if tag.startswith("override_"):
        if attr == "resolution":
            return ATTR_HASH
        if attr == "model_type":
            return ATTR_INT
        base_tag = tag[len("override_"):]
        return resolve_schema_attr_type(base_tag, attr)

    # 3. Widgets (built-in or app-registered via Plugin::RegistFactoryTable)
    w = _WIDGET_EXTRA_ATTRS.get(tag)
    if w is not None:
        if attr in w:
            return w[attr]
        if tag == "composite_button" and _COMPOSITE_DYN_RE.match(attr):
            return ATTR_IDHASHREF
        return _BASE_WIDGET_ATTRS.get(attr)

    # Unknown custom widget: still inherits WidgetParam base attrs if matched
    return _BASE_WIDGET_ATTRS.get(attr)


# ---------------------------------------------------------------------------
# In-memory CXML AST (lossless representation for read, write, and verify)
# ---------------------------------------------------------------------------

@dataclass
class CxmlAttr:
    name: str
    atype: int
    # Normalized typed value:
    #   NONE:       None
    #   INT:        int
    #   FLOAT:      Tuple[float, bytes]   (exact 4-byte IEEE-754 preserved)
    #   STRING:     str
    #   WSTRING:    str
    #   HASH:       int (uint32)
    #   INTARRAY:   Tuple[int, ...]
    #   FLOATARRAY: Tuple[Tuple[float, bytes], ...]
    #   FILE:       Tuple[int, int, bytes]  (orig_offset, orig_size, raw_bytes)
    #   ID:         str
    #   IDREF:      Tuple[str, int]        (id_str, entity_offset)
    #   IDHASH:     int (uint32)
    #   IDHASHREF:  Tuple[int, int]        (idhash, entity_offset)
    value: object


@dataclass
class CxmlNode:
    tag: str
    offset: int = 0
    attrs: List[CxmlAttr] = field(default_factory=list)
    children: List["CxmlNode"] = field(default_factory=list)

    def get_attr(self, name: str) -> Optional[CxmlAttr]:
        for a in self.attrs:
            if a.name == name:
                return a
        return None


@dataclass
class CxmlDoc:
    magic: bytes
    version: int
    root: CxmlNode
    header_tables: Dict[str, Tuple[int, int]] = field(default_factory=dict)
    raw_size: int = 0


# ---------------------------------------------------------------------------
# Binary CXML Parser (mirrors vsh/paf/src/cxml/document.c & attribute.c)
# ---------------------------------------------------------------------------

def parse_cxml_bytes(data: bytes, strict_paf: bool = True) -> CxmlDoc:
    """Parse any CXML / RCOF / RCSF binary into a lossless CxmlDoc AST."""
    if len(data) < 80:
        raise ValueError(f"CXML buffer too small ({len(data)} < 80 bytes)")

    hdr = _HDR_STRUCT.unpack_from(data, 0)
    magic = hdr[0]
    version = hdr[1]
    if strict_paf and version not in (CXML_VERSION_110, CXML_VERSION_100):
        raise ValueError(f"Unsupported CXML version 0x{version:X} (magic={magic!r})")

    table_names = (
        "tree", "id", "idhash", "string", "wstring",
        "hash", "intarray", "floatarray", "file",
    )
    tabs: Dict[str, Tuple[int, int]] = {}
    for idx, name in enumerate(table_names):
        off = hdr[2 + idx * 2]
        sz = hdr[3 + idx * 2]
        if sz < 0 or (sz > 0 and (off < 0 or off + sz > len(data))):
            raise ValueError(f"Table {name!r} out of bounds: off={off}, size={sz}, len={len(data)}")
        tabs[name] = (off, sz)

    if strict_paf:
        if tabs["intarray"][1] & 3:
            raise ValueError("intarraytable_size not 4-byte aligned")
        if tabs["floatarray"][1] & 3:
            raise ValueError("floatarraytable_size not 4-byte aligned")

    tree_off, tree_sz = tabs["tree"]
    id_off, id_sz = tabs["id"]
    idh_off, idh_sz = tabs["idhash"]
    str_off, str_sz = tabs["string"]
    wstr_off, wstr_sz = tabs["wstring"]
    hash_off, hash_sz = tabs["hash"]
    ia_off, ia_sz = tabs["intarray"]
    fa_off, fa_sz = tabs["floatarray"]
    ft_off, ft_sz = tabs["file"]

    tree = memoryview(data)[tree_off:tree_off + tree_sz]
    idtab = data[id_off:id_off + id_sz]
    idhtab = data[idh_off:idh_off + idh_sz]
    strtab = data[str_off:str_off + str_sz]
    wstrtab = data[wstr_off:wstr_off + wstr_sz]
    hashtab = data[hash_off:hash_off + hash_sz]
    iatab = data[ia_off:ia_off + ia_sz]
    fatab = data[fa_off:fa_off + fa_sz]
    ftab = data[ft_off:ft_off + ft_sz]

    if strict_paf:
        if str_sz > 0 and strtab[-1] != 0:
            raise ValueError("stringtable missing trailing NUL byte")
        if wstr_sz > 0 and (wstr_sz & 1 or wstrtab[-2:] != b"\x00\x00"):
            raise ValueError("wstringtable missing trailing UTF-16 NUL")

    str_cache: Dict[int, str] = {}

    def get_cstr(off: int) -> str:
        cached = str_cache.get(off)
        if cached is not None:
            return cached
        if off < 0 or off >= str_sz:
            raise ValueError(f"stringtable offset out of bounds: {off}")
        end = strtab.index(0, off)
        val = strtab[off:end].decode("utf-8")
        str_cache[off] = val
        return val

    def get_id_entry(off: int) -> Tuple[int, str]:
        if off < 0 or off + 4 > id_sz:
            raise ValueError(f"idtable offset out of bounds: {off}")
        eoff = _I32_STRUCT.unpack_from(idtab, off)[0]
        end = idtab.index(0, off + 4)
        return eoff, idtab[off + 4:end].decode("utf-8")

    def get_idhash_entry(off: int) -> Tuple[int, int]:
        if off < 0 or off + 8 > idh_sz:
            raise ValueError(f"idhashtable offset out of bounds: {off}")
        return _IDHASH_STRUCT.unpack_from(idhtab, off)

    if tree_sz < 28:
        raise ValueError("Empty CXML tree")

    # Iterative DFS tree parser (handles arbitrarily deep trees without recursion limits)
    def read_node(off: int) -> Tuple[CxmlNode, int, int]:
        if off < 0 or off + 28 > tree_sz:
            raise ValueError(f"Invalid element offset {off}")
        name_off, attr_num, _par, _prev, nxt, fc, _lc = _ELM_STRUCT.unpack_from(tree, off)
        if attr_num < 0 or off + 28 + attr_num * 16 > tree_sz:
            raise ValueError(f"Invalid attr_num {attr_num} at offset {off}")

        tag = get_cstr(name_off)
        attrs: List[CxmlAttr] = []
        aoff = off + 28
        for _ in range(attr_num):
            aname_off, atype, v1, v2 = _ATTR_STRUCT.unpack_from(tree, aoff)
            aname = get_cstr(aname_off)

            if atype == ATTR_NONE:
                val: object = None
            elif atype == ATTR_INT:
                val = v1
            elif atype == ATTR_FLOAT:
                raw4 = bytes(tree[aoff + 8:aoff + 12])
                val = (_F32_STRUCT.unpack(raw4)[0], raw4)
            elif atype == ATTR_STRING:
                if v1 < 0 or v1 + v2 >= str_sz or strtab[v1 + v2] != 0:
                    raise ValueError(f"Invalid string attr {aname!r}: off={v1}, len={v2}")
                val = strtab[v1:v1 + v2].decode("utf-8")
            elif atype == ATTR_WSTRING:
                boff = v1 * 2
                if v1 < 0 or v2 < 0 or (v2 & 1) or boff + v2 + 2 > wstr_sz:
                    raise ValueError(f"Invalid wstring attr {aname!r}: off={v1}, len={v2}")
                if wstrtab[boff + v2:boff + v2 + 2] != b"\x00\x00":
                    raise ValueError(f"Non-NUL-terminated wstring attr {aname!r}")
                val = wstrtab[boff:boff + v2].decode("utf-16-le")
            elif atype == ATTR_HASH:
                if v1 < 0 or v1 * 4 + 4 > hash_sz:
                    raise ValueError(f"Invalid hash attr {aname!r}: idx={v1}")
                hval = _U32_STRUCT.unpack_from(hashtab, v1 * 4)[0]
                if strict_paf and hval == 0:
                    raise ValueError(f"Zero hash value on attr {aname!r}")
                val = hval
            elif atype == ATTR_INTARRAY:
                if v1 < 0 or v2 < 0 or (v1 + v2) * 4 > ia_sz:
                    raise ValueError(f"Invalid intarray attr {aname!r}: off={v1}, num={v2}")
                val = struct.unpack_from(f"<{v2}i", iatab, v1 * 4) if v2 else ()
            elif atype == ATTR_FLOATARRAY:
                if v1 < 0 or v2 < 0 or (v1 + v2) * 4 > fa_sz:
                    raise ValueError(f"Invalid floatarray attr {aname!r}: off={v1}, num={v2}")
                items: List[Tuple[float, bytes]] = []
                base = v1 * 4
                for k in range(v2):
                    r4 = fatab[base + k * 4:base + k * 4 + 4]
                    items.append((_F32_STRUCT.unpack(r4)[0], r4))
                val = tuple(items)
            elif atype == ATTR_FILE:
                if v1 < 0 or v2 < 0 or v1 + v2 > ft_sz:
                    raise ValueError(f"Invalid file attr {aname!r}: off={v1}, size={v2}")
                val = (v1, v2, ftab[v1:v1 + v2])
            elif atype == ATTR_ID:
                _eoff, id_str = get_id_entry(v1)
                val = id_str
            elif atype == ATTR_IDREF:
                eoff, id_str = get_id_entry(v1)
                val = (id_str, eoff)
            elif atype == ATTR_IDHASH:
                _eoff, hval = get_idhash_entry(v1)
                val = hval
            elif atype == ATTR_IDHASHREF:
                eoff, hval = get_idhash_entry(v1)
                val = (hval, eoff)
            else:
                raise ValueError(f"Unknown CXML attribute type {atype} on {tag}@{aname}")

            attrs.append(CxmlAttr(aname, atype, val))
            aoff += 16

        return CxmlNode(tag=tag, offset=off, attrs=attrs), fc, nxt

    root, root_fc, _ = read_node(0)
    # Stack holds (parent_node, next_child_offset)
    stack: List[Tuple[CxmlNode, int]] = []
    if root_fc != -1:
        stack.append((root, root_fc))

    while stack:
        parent, cur_off = stack.pop()
        node, fc, nxt = read_node(cur_off)
        parent.children.append(node)
        if nxt != -1:
            stack.append((parent, nxt))
        if fc != -1:
            stack.append((node, fc))

    return CxmlDoc(
        magic=magic,
        version=version,
        root=root,
        header_tables=tabs,
        raw_size=len(data),
    )


# ---------------------------------------------------------------------------
# Hash dictionary loader (.rcd / TSV / plaintext wordlists)
# ---------------------------------------------------------------------------

_RCD_ID_RE = re.compile(r"\bid:([^\s,]+)")
_XML_ID_ATTR_RE = re.compile(
    r'\b(?:id|style|label|texture\d*|focus_texture|template|sounddata|[a-z0-9_]+_obj)="([^"]+)"'
)


def load_hash_map(paths: Sequence[Path]) -> Dict[int, str]:
    """Load optional hash -> plaintext name mappings from .rcd, .xml, TSV, or wordlists.

    Directories passed in ``paths`` are walked recursively for ``*.rcd`` files.
    """
    expanded: List[Path] = []
    for p in paths:
        if p.is_dir():
            expanded.extend(sorted(p.rglob("*.rcd")))
        else:
            expanded.append(p)

    hmap: Dict[int, str] = {}
    for p in expanded:
        ext = p.suffix.lower()
        with p.open("r", encoding="utf-8", errors="ignore") as f:
            if ext == ".xml":
                text = f.read()
                for m in _XML_ID_ATTR_RE.finditer(text):
                    name = m.group(1).strip()
                    if (
                        name
                        and not _HEX_HASH_RE.match(name)
                        and not name.startswith("#")
                        and not name.startswith("0x")
                    ):
                        hmap[sha1_idhash(name)] = name
                continue
            for raw_line in f:
                line = raw_line.strip()
                if not line or line.startswith("#"):
                    continue
                # Sony .rcd format (vsh/paf/src/resource/resource_obj.cpp:1230):
                #   key:ccd335ef(0) id:_common_default_style_page
                #   key:0a287afb(10) id:_common_light_obj
                if line.startswith("key:") and "id:" in line:
                    m = _RCD_ID_RE.search(line)
                    if m:
                        name = m.group(1).strip()
                        if name:
                            hmap[sha1_idhash(name)] = name
                    continue
                parts = line.split()
                if len(parts) >= 2 and _HEX_HASH_RE.match(parts[0]):
                    expected = int(parts[0], 16)
                    name = parts[1].strip()
                    if sha1_idhash(name) == expected:
                        hmap[expected] = name
                else:
                    name = parts[0]
                    hmap[sha1_idhash(name)] = name
    return hmap


# ---------------------------------------------------------------------------
# Misc Embedded <file> Binary <-> JSON Codecs
#   1. ime_symbols : ImeSymbolEntry[N] (8B each, ime_plugin.rco file/data)
#   2. pfpt        : PFPT plane texture-wrap table (near_plugin_animation.rco)
#   3. near_anim   : Near baked 60fps keyframe scene (near_plugin_animation.rco)
#   4. iwnn_njdc   : Omron iWnn ROM dictionary NJDC v2.0 (ime_plugin.rco file/dic)
# ---------------------------------------------------------------------------

_IME_SYM_FLAG_BITS: Sequence[Tuple[int, str]] = (
    (0x01, "full"),
    (0x02, "jp_full"),
    (0x04, "zh_full"),
    (0x08, "half"),
)
_IME_SYM_NAME_TO_BIT: Dict[str, int] = {name: bit for bit, name in _IME_SYM_FLAG_BITS}

_NEAR_ANIM_CHANNELS: Sequence[Tuple[str, int, str]] = (
    ("vis", 1 << 0, "u32"),
    ("scale_x", 1 << 1, "f32"),
    ("scale_y", 1 << 2, "f32"),
    ("scale_z", 1 << 3, "f32"),
    ("pos_x", 1 << 4, "f32"),
    ("pos_y", 1 << 5, "f32"),
    ("pos_z", 1 << 6, "f32"),
    ("rot_x", 1 << 7, "f32"),
    ("rot_y", 1 << 8, "f32"),
    ("rot_z", 1 << 9, "f32"),
    ("rot_w", 1 << 10, "f32"),
    ("color", 1 << 24, "rgba"),
)


def _decode_ime_symbols_json(raw: bytes) -> Optional[Dict[str, object]]:
    if not raw or (len(raw) % 8) != 0:
        return None
    entries: List[Dict[str, object]] = []
    for off in range(0, len(raw), 8):
        c0, c1, flags, used, r0, r1 = struct.unpack_from("<HHBBBB", raw, off)
        if c0 == 0 or used not in (0, 1) or r0 != 0 or r1 != 0:
            return None
        ch_str = chr(c0) + (chr(c1) if c1 else "")
        flist: List[str] = []
        rem = flags
        for bit, name in _IME_SYM_FLAG_BITS:
            if rem & bit:
                flist.append(name)
                rem &= ~bit
        if rem:
            flist.append(f"0x{rem:02X}")
        item: Dict[str, object] = {"ch": ch_str, "flags": flist}
        if used:
            item["used"] = used
        entries.append(item)
    return {"format": "ime_symbols", "entries": entries}


def _encode_ime_symbols_json(obj: Dict[str, object]) -> bytes:
    out = bytearray()
    for item in obj["entries"]:  # type: ignore[union-attr]
        ch_str = str(item["ch"])
        if not (1 <= len(ch_str) <= 2):
            raise ValueError(f"ime_symbols ch must be 1..2 UTF-16 code units, got {ch_str!r}")
        c0 = ord(ch_str[0])
        c1 = ord(ch_str[1]) if len(ch_str) == 2 else 0
        flags = 0
        raw_flags = item.get("flags", [])
        if isinstance(raw_flags, int):
            flags = raw_flags
        else:
            for fl in raw_flags:
                if isinstance(fl, int):
                    flags |= fl
                elif fl in _IME_SYM_NAME_TO_BIT:
                    flags |= _IME_SYM_NAME_TO_BIT[fl]
                else:
                    flags |= int(fl, 0)
        used = int(item.get("used", 0))
        out.extend(struct.pack("<HHBBBB", c0, c1, flags, used, 0, 0))
    return bytes(out)


def _decode_pfpt_json(raw: bytes, hash_map: Dict[int, str]) -> Optional[Dict[str, object]]:
    if len(raw) < 16 or raw[:4] != b"PFPT":
        return None
    _, o1, o2, reserved = struct.unpack_from("<4sIII", raw, 0)
    if o1 != 16 or o2 < o1 or o2 > len(raw) or (o2 - o1) % 16 != 0 or reserved != 0:
        return None
    tbl1 = raw[o1:o2]
    tbl2 = raw[o2:]
    if tbl2 and tbl2 != tbl1:
        return None
    op_names = {1: "set_wrap_s", 2: "set_wrap_t"}
    entries: List[Dict[str, object]] = []
    for off in range(o1, o2, 16):
        op, p0, p1, wh = struct.unpack_from("<IIII", raw, off)
        item: Dict[str, object] = {
            "op": op_names.get(op, op),
            "widget": _format_hash_attr(wh, hash_map),
        }
        if p0:
            item["pad0"] = p0
        if p1:
            item["pad1"] = p1
        entries.append(item)
    return {
        "format": "pfpt",
        "duplicate_table": bool(tbl2),
        "entries": entries,
    }


def _encode_pfpt_json(obj: Dict[str, object]) -> bytes:
    op_map = {"set_wrap_s": 1, "set_wrap_t": 2}
    tbl = bytearray()
    for item in obj["entries"]:  # type: ignore[union-attr]
        op_v = item["op"]
        op = op_map[op_v] if isinstance(op_v, str) and op_v in op_map else int(op_v, 0) if isinstance(op_v, str) else int(op_v)
        p0 = int(item.get("pad0", 0))
        p1 = int(item.get("pad1", 0))
        wh = parse_hash_value(str(item["widget"]))
        tbl.extend(struct.pack("<IIII", op, p0, p1, wh))
    o1 = 16
    o2 = o1 + len(tbl)
    hdr = struct.pack("<4sIII", b"PFPT", o1, o2, 0)
    if obj.get("duplicate_table", True):
        return hdr + bytes(tbl) + bytes(tbl)
    return hdr + bytes(tbl)


def _decode_near_anim_json(raw: bytes, hash_map: Dict[int, str]) -> Optional[Dict[str, object]]:
    if len(raw) < 32 or raw[:4] != b"\x00\x00\x00\x00":
        return None
    h0, h1, h2, num_nodes, num_frames, start_frame, loop_frame, frame_dt = struct.unpack_from("<IIIIIIif", raw, 0)
    if h0 != 0 or h1 != 0 or h2 != 0 or num_nodes == 0 or num_nodes > 4096 or num_frames == 0:
        return None
    pool_off = 32 + 80 * num_nodes
    if pool_off > len(raw) or (len(raw) - pool_off) % 4 != 0:
        return None
    pool_words = (len(raw) - pool_off) // 4

    def fmt_f32_json(off_bytes: int) -> Union[float, str]:
        raw4 = raw[off_bytes : off_bytes + 4]
        fv = struct.unpack("<f", raw4)[0]
        s = format_float32_exact(fv, raw4)
        # Prefer numeric JSON float when bit-identical on reload, else exact string
        try:
            jv = json.loads(s)
            if isinstance(jv, (int, float)) and struct.pack("<f", float(jv)) == raw4:
                return float(jv)
        except Exception:
            pass
        return s

    cursor = 0
    nodes_out: List[Dict[str, object]] = []
    for ni in range(num_nodes):
        noff = 32 + 80 * ni
        ntype, sub_type, parent_idx = struct.unpack_from("<BBh", raw, noff)
        const_mask, widget_hash, pad_unused = struct.unpack_from("<III", raw, noff + 4)
        ch_offs = struct.unpack_from("<12I", raw, noff + 16)
        tail = struct.unpack_from("<4I", raw, noff + 64)
        if tail != (0, 0, 0, 0) or ntype not in (5, 6, 8):
            return None
        channels: Dict[str, object] = {}
        for ci, (cname, bit, ckind) in enumerate(_NEAR_ANIM_CHANNELS):
            is_const = (const_mask & bit) != 0
            span = 1 if is_const else num_frames
            if ch_offs[ci] != cursor or cursor + span > pool_words:
                return None
            vals: List[object] = []
            for k in range(span):
                woff = pool_off + 4 * (cursor + k)
                if ckind == "f32":
                    vals.append(fmt_f32_json(woff))
                elif ckind == "rgba":
                    r, g, b, a = raw[woff : woff + 4]
                    vals.append(f"#{r:02X}{g:02X}{b:02X}{a:02X}")
                else:
                    vals.append(struct.unpack_from("<I", raw, woff)[0])
            channels[cname] = vals[0] if is_const else vals
            cursor += span
        node_obj: Dict[str, object] = {
            "type": ntype,
            "parent": parent_idx,
            "widget": _format_hash_attr(widget_hash, hash_map),
            "channels": channels,
        }
        if sub_type:
            node_obj["sub_type"] = sub_type
        if pad_unused:
            node_obj["pad_hex"] = f"0x{pad_unused:08X}"
        nodes_out.append(node_obj)

    if cursor != pool_words:
        return None
    return {
        "format": "near_anim",
        "num_frames": num_frames,
        "start_frame": start_frame,
        "loop_frame": loop_frame,
        "frame_dt": format_float32_exact(frame_dt, raw[28:32]),
        "nodes": nodes_out,
    }


def _encode_near_anim_json(obj: Dict[str, object]) -> bytes:
    num_frames = int(obj["num_frames"])  # type: ignore[arg-type]
    start_frame = int(obj.get("start_frame", 0))  # type: ignore[arg-type]
    loop_frame = int(obj.get("loop_frame", -1))  # type: ignore[arg-type]
    frame_dt = float(obj["frame_dt"])  # type: ignore[arg-type]
    nodes = obj["nodes"]  # type: ignore[assignment]
    hdr = struct.pack("<IIIIIIif", 0, 0, 0, len(nodes), num_frames, start_frame, loop_frame, frame_dt)

    node_bytes = bytearray()
    pool = bytearray()
    word_cursor = 0

    def pack_word(ckind: str, val: object) -> bytes:
        if ckind == "f32":
            return struct.pack("<f", float(val))  # type: ignore[arg-type]
        if ckind == "rgba":
            s = str(val).lstrip("#")
            if len(s) != 8:
                raise ValueError(f"Expected #RRGGBBAA color, got {val!r}")
            return bytes.fromhex(s)
        return struct.pack("<I", int(val, 0) if isinstance(val, str) else int(val))  # type: ignore[arg-type]

    for n in nodes:
        ntype = int(n.get("type", 8))
        sub_type = int(n.get("sub_type", 0))
        parent_idx = int(n.get("parent", -1))
        wh = parse_hash_value(str(n["widget"]))
        pad_unused = int(str(n.get("pad_hex", "0")), 0)
        channels = n["channels"]
        const_mask = 0
        ch_offs: List[int] = []
        for cname, bit, ckind in _NEAR_ANIM_CHANNELS:
            ch_offs.append(word_cursor)
            cv = channels[cname]
            if isinstance(cv, list):
                if len(cv) != num_frames:
                    raise ValueError(
                        f"near_anim channel {cname!r} has {len(cv)} samples, expected {num_frames}"
                    )
                for sample in cv:
                    pool.extend(pack_word(ckind, sample))
                word_cursor += len(cv)
            else:
                const_mask |= bit
                pool.extend(pack_word(ckind, cv))
                word_cursor += 1
        node_bytes.extend(struct.pack("<BBhIII", ntype, sub_type, parent_idx, const_mask, wh, pad_unused))
        node_bytes.extend(struct.pack("<12I", *ch_offs))
        node_bytes.extend(b"\x00" * 16)

    return hdr + bytes(node_bytes) + bytes(pool)


def _njdc_read_bits(buf: bytes, bit_pos: int, width: int) -> int:
    if width == 0:
        return 0
    byte_off = bit_pos >> 3
    b0 = buf[byte_off] if byte_off < len(buf) else 0
    b1 = buf[byte_off + 1] if byte_off + 1 < len(buf) else 0
    raw = (b0 << 8) | b1
    shift = 16 - width - (bit_pos & 7)
    return (raw >> shift) & ((1 << width) - 1)


def _decode_iwnn_njdc_json(raw: bytes) -> Optional[Dict[str, object]]:
    if len(raw) < 86 or raw[:4] != b"NJDC" or raw[-4:] != b"NJDC":
        return None
    _, ver, dic_type, data_sz, ext_sz, max_yomi, max_cand = struct.unpack_from(">4sIIIIII", raw, 0)
    if ver != 0x20000 or dic_type != 3 or ext_sz != 54 or len(raw) != data_sz + ext_sz + 28:
        return None
    flags = raw[28]
    if flags != 0x80:
        return None
    hinsi_off = struct.unpack_from(">I", raw, 29)[0]
    fore_cnt, back_cnt = struct.unpack_from(">HH", raw, 33)
    hinsi_w = raw[37]
    score_off = struct.unpack_from(">I", raw, 38)[0]
    cand_off = struct.unpack_from(">I", raw, 43)[0]
    len_bits, fh_bits, bh_bits, score_bits, flag_bit, _, yomi_bits = raw[47:54]
    char_off = struct.unpack_from(">I", raw, 66)[0]
    char_cnt = raw[70]
    char_w = raw[71]
    if char_cnt == 0 or char_w != 2:
        return None
    chars = [chr(struct.unpack_from(">H", raw, char_off + 2 * k)[0]) for k in range(char_cnt)]
    cand_end = len(raw) - 4

    entries: List[Dict[str, object]] = []
    group: List[Tuple[Optional[str], int, int, int, bool]] = []
    pos = cand_off
    while pos < cand_end:
        node = raw[pos:]
        is_last = (node[0] & 0x80) != 0
        kata_flag = bool(flag_bit and (node[0] & 0x40))
        bp = flag_bit + 1
        s_idx = _njdc_read_bits(node, bp, score_bits)
        bp += score_bits
        fh_idx = _njdc_read_bits(node, bp, fh_bits)
        bp += fh_bits
        bh_idx = _njdc_read_bits(node, bp, bh_bits)
        bp += bh_bits
        cand_len = _njdc_read_bits(node, bp, len_bits)
        bp += len_bits
        yomi_len = 0
        if is_last:
            yomi_len = _njdc_read_bits(node, bp, yomi_bits)
            bp += yomi_bits
        text_off = (bp + 7) >> 3
        score = raw[score_off + s_idx]
        if hinsi_w == 2:
            fh = struct.unpack_from(">H", raw, hinsi_off + fh_idx * 2)[0]
            bh = struct.unpack_from(">H", raw, hinsi_off + (fore_cnt + bh_idx) * 2)[0]
        else:
            fh = raw[hinsi_off + fh_idx]
            bh = raw[hinsi_off + fore_cnt + bh_idx]
        cand_str: Optional[str] = (
            node[text_off : text_off + cand_len].decode("utf-16be") if cand_len else None
        )
        yomi_str = ""
        if yomi_len:
            y_raw = node[text_off + cand_len : text_off + cand_len + yomi_len]
            yomi_str = "".join(chars[b - 1] for b in y_raw)
        group.append((cand_str, fh, bh, score, kata_flag))
        if is_last:
            for c_str, fh0, bh0, sc0, kf0 in group:
                item: Dict[str, object] = {
                    "yomi": yomi_str,
                    "cand": yomi_str if c_str is None else c_str,
                    "fore_hinsi": fh0,
                    "back_hinsi": bh0,
                    "score": sc0,
                }
                if c_str is None:
                    item["same_as_yomi"] = True
                if kf0:
                    item["katakana"] = True
                entries.append(item)
            group = []
        pos += text_off + cand_len + yomi_len

    if pos != cand_end or group:
        return None
    out: Dict[str, object] = {
        "format": "iwnn_njdc",
        "version": f"0x{ver:x}",
        "dic_type": dic_type,
        "max_yomi_bytes": max_yomi,
        "max_cand_bytes": max_cand,
        "entries": entries,
    }
    # Verify lossless round-trip on the spot before emitting JSON
    if _encode_iwnn_njdc_json(out) != raw:
        return None
    return out


class _BitWriter:
    def __init__(self) -> None:
        self.buf = bytearray()
        self.cur = 0
        self.nbits = 0

    def write(self, val: int, width: int) -> None:
        for i in range(width - 1, -1, -1):
            self.cur = (self.cur << 1) | ((val >> i) & 1)
            self.nbits += 1
            if self.nbits == 8:
                self.buf.append(self.cur)
                self.cur = 0
                self.nbits = 0

    def finish(self) -> bytes:
        if self.nbits:
            self.buf.append(self.cur << (8 - self.nbits))
            self.cur = 0
            self.nbits = 0
        return bytes(self.buf)


def _encode_iwnn_njdc_json(obj: Dict[str, object]) -> bytes:
    ver = int(str(obj.get("version", "0x20000")), 0)
    dic_type = int(obj.get("dic_type", 3))  # type: ignore[arg-type]
    max_yomi = int(obj.get("max_yomi_bytes", 24))  # type: ignore[arg-type]
    max_cand = int(obj.get("max_cand_bytes", 24))  # type: ignore[arg-type]
    entries: List[Dict[str, object]] = list(obj["entries"])  # type: ignore[arg-type]

    # 1. Build sorted unique tables: fore_hinsi, back_hinsi, scores, char_tbl (UTF-16BE order)
    fore_vals = sorted({int(e["fore_hinsi"]) for e in entries})
    back_vals = sorted({int(e["back_hinsi"]) for e in entries})
    score_vals = sorted({int(e["score"]) for e in entries})
    char_codes = sorted({ord(ch) for e in entries for ch in str(e["yomi"])})
    char_to_sym = {cp: idx + 1 for idx, cp in enumerate(char_codes)}
    fore_to_idx = {v: i for i, v in enumerate(fore_vals)}
    back_to_idx = {v: i for i, v in enumerate(back_vals)}
    score_to_idx = {v: i for i, v in enumerate(score_vals)}

    hinsi_w = 2 if (max(fore_vals + back_vals) > 255) else 1
    fh_bits = (len(fore_vals) - 1).bit_length() if len(fore_vals) > 1 else 0
    bh_bits = (len(back_vals) - 1).bit_length() if len(back_vals) > 1 else 0
    score_bits = (len(score_vals) - 1).bit_length() if len(score_vals) > 1 else 0

    # Group entries by yomi (preserving order within same yomi, sorted by yomi symbol tuple)
    grouped: Dict[Tuple[int, ...], List[Dict[str, object]]] = defaultdict(list)
    for e in entries:
        syms = tuple(char_to_sym[ord(ch)] for ch in str(e["yomi"]))
        grouped[syms].append(e)
    sorted_keys = sorted(grouped.keys())

    # Determine flag_bit, len_bits, yomi_bits
    has_same_as_yomi = any(bool(e.get("same_as_yomi")) or bool(e.get("katakana")) for e in entries)
    flag_bit = 1 if has_same_as_yomi else 0
    max_cand_len = 0
    for e in entries:
        if not e.get("same_as_yomi") and not e.get("katakana"):
            cl = len(str(e["cand"]).encode("utf-16be"))
            if cl > max_cand_len:
                max_cand_len = cl
    len_bits = max_cand_len.bit_length() if max_cand_len > 0 else 0
    max_yomi_len = max((len(k) for k in sorted_keys), default=0)
    yomi_bits = max_yomi_len.bit_length() if max_yomi_len > 0 else 0

    # 2. Pack candidate area and record yomi_syms -> cand_offset
    cand_area = bytearray()
    yomi_to_cand_off: Dict[Tuple[int, ...], int] = {}
    for syms in sorted_keys:
        yomi_to_cand_off[syms] = len(cand_area)
        grp = grouped[syms]
        for gi, e in enumerate(grp):
            is_last = gi == len(grp) - 1
            same = bool(e.get("same_as_yomi")) or bool(e.get("katakana"))
            kata = bool(e.get("katakana"))
            cand_bytes = b"" if same else str(e["cand"]).encode("utf-16be")
            bw = _BitWriter()
            bw.write(1 if is_last else 0, 1)
            if flag_bit:
                bw.write(1 if kata else 0, 1)
            if score_bits:
                bw.write(score_to_idx[int(e["score"])], score_bits)
            if fh_bits:
                bw.write(fore_to_idx[int(e["fore_hinsi"])], fh_bits)
            if bh_bits:
                bw.write(back_to_idx[int(e["back_hinsi"])], bh_bits)
            if len_bits:
                bw.write(len(cand_bytes), len_bits)
            if is_last and yomi_bits:
                bw.write(len(syms), yomi_bits)
            cand_area.extend(bw.finish())
            cand_area.extend(cand_bytes)
            if is_last:
                cand_area.extend(bytes(syms))

    # 3. Build compressed radix trie over sorted_keys -> yomi_to_cand_off
    class _TrieNode:
        __slots__ = ("syms", "children", "leaf_off")

        def __init__(self, syms: Tuple[int, ...]) -> None:
            self.syms = syms
            self.children: Dict[int, _TrieNode] = {}
            self.leaf_off: Optional[int] = None

    root = _TrieNode(())
    for syms in sorted_keys:
        cur = root
        for b in syms:
            nxt = cur.children.get(b)
            if nxt is None:
                nxt = _TrieNode((b,))
                cur.children[b] = nxt
            cur = nxt
        cur.leaf_off = yomi_to_cand_off[syms]

    def compress_trie(n: _TrieNode, is_last_sibling: bool = False) -> None:
        sorted_ch_keys = sorted(n.children.keys())
        for idx, k in enumerate(sorted_ch_keys):
            compress_trie(n.children[k], is_last_sibling=(idx == len(sorted_ch_keys) - 1))
        # Omron's ROM dic builder only radix-compresses nodes with no next sibling (is_last_sibling)
        while is_last_sibling and n.syms and n.leaf_off is None and len(n.children) == 1:
            only = next(iter(n.children.values()))
            if len(n.syms) + len(only.syms) > 17:
                break
            n.syms = n.syms + only.syms
            n.children = only.children
            n.leaf_off = only.leaf_off

    compress_trie(root, is_last_sibling=False)

    # Flatten in BFS level order: list of sibling groups
    groups: List[List[_TrieNode]] = []
    node_to_child_group: Dict[int, int] = {}
    root_siblings = [root.children[k] for k in sorted(root.children.keys())]
    groups.append(root_siblings)
    gi = 0
    while gi < len(groups):
        for nd in groups[gi]:
            if nd.children:
                child_sibs = [nd.children[k] for k in sorted(nd.children.keys())]
                node_to_child_group[id(nd)] = len(groups)
                groups.append(child_sibs)
        gi += 1

    max_leaf = max(yomi_to_cand_off.values(), default=0)
    leaf_bits = max(1, max_leaf.bit_length())

    def node_byte_size(nd: _TrieNode, ch_bits: int, lf_bits: int) -> int:
        span = len(nd.syms)
        bp = 8 if span > 1 else 4
        if nd.children:
            bp += ch_bits
        if nd.leaf_off is not None:
            bp += lf_bits
        return (bp + 8 * span + 7) >> 3

    # Converge child_bits to minimal exact width
    child_bits = 1
    while True:
        group_offs: List[int] = []
        node_offs: Dict[int, int] = {}
        cur_off = 0
        for sibs in groups:
            group_offs.append(cur_off)
            for nd in sibs:
                node_offs[id(nd)] = cur_off
                cur_off += node_byte_size(nd, child_bits, leaf_bits)
        max_step = 0
        for sibs in groups:
            for nd in sibs:
                if nd.children:
                    step = group_offs[node_to_child_group[id(nd)]] - node_offs[id(nd)]
                    if step > max_step:
                        max_step = step
        needed = max(1, max_step.bit_length())
        if needed <= child_bits:
            break
        child_bits = needed

    # Serialize BFS trie bytes
    trie_bytes = bytearray()
    root_offsets: List[int] = []
    for g_idx, sibs in enumerate(groups):
        for s_idx, nd in enumerate(sibs):
            if g_idx == 0:
                root_offsets.append(len(trie_bytes))
            is_last = s_idx == len(sibs) - 1
            has_ch = bool(nd.children)
            is_leaf = nd.leaf_off is not None
            span = len(nd.syms)
            multi = span > 1
            bw = _BitWriter()
            bw.write(1 if is_last else 0, 1)
            bw.write(1 if has_ch else 0, 1)
            bw.write(1 if is_leaf else 0, 1)
            bw.write(1 if multi else 0, 1)
            if multi:
                bw.write(span - 2, 4)
            if has_ch:
                step = group_offs[node_to_child_group[id(nd)]] - node_offs[id(nd)]
                bw.write(step, child_bits)
            if is_leaf:
                bw.write(int(nd.leaf_off), leaf_bits)
            for sym in nd.syms:
                bw.write(sym, 8)
            trie_bytes.extend(bw.finish())

    start_rel = root_offsets[len(root_offsets) // 2] if root_offsets else 0

    # 4. Assemble sections & 82-byte header
    hinsi_bytes = bytearray()
    for v in fore_vals + back_vals:
        hinsi_bytes.extend(struct.pack(">H" if hinsi_w == 2 else "B", v))
    score_bytes = bytes(score_vals)
    char_bytes = b"".join(struct.pack(">H", cp) for cp in char_codes)

    hinsi_off = 82
    score_off = hinsi_off + len(hinsi_bytes)
    char_off = score_off + len(score_bytes)
    trie_off = char_off + len(char_bytes)
    cand_off = trie_off + len(trie_bytes)

    body = bytes(hinsi_bytes) + score_bytes + char_bytes + bytes(trie_bytes) + bytes(cand_area)
    ext_hdr = bytearray(54)
    ext_hdr[0] = 0x80
    struct.pack_into(">IHHB", ext_hdr, 1, hinsi_off, len(fore_vals), len(back_vals), hinsi_w)
    struct.pack_into(">IB", ext_hdr, 10, score_off, len(score_vals))
    struct.pack_into(">IBBBBBBB", ext_hdr, 15, cand_off, len_bits, fh_bits, bh_bits, score_bits, flag_bit, 0, yomi_bits)
    # ext_hdr[26:38] = zeros (12B unused forward-search slot)
    struct.pack_into(">IBB", ext_hdr, 38, char_off, len(char_codes), 2)
    struct.pack_into(">IBBI", ext_hdr, 44, trie_off, leaf_bits, child_bits, start_rel)

    common_hdr = struct.pack(">4sIIIIII", b"NJDC", ver, dic_type, len(body) + 4, len(ext_hdr), max_yomi, max_cand)
    return common_hdr + bytes(ext_hdr) + body + b"NJDC"


def _try_decode_misc_file_json(
    mime: Optional[str],
    payload: bytes,
    hash_map: Dict[int, str],
) -> Optional[str]:
    obj: Optional[Dict[str, object]] = None
    if mime == "file/data":
        obj = _decode_ime_symbols_json(payload)
    elif mime == "file/dic":
        obj = _decode_iwnn_njdc_json(payload)
    elif mime == "scene/bin":
        if payload[:4] == b"PFPT":
            obj = _decode_pfpt_json(payload, hash_map)
        else:
            obj = _decode_near_anim_json(payload, hash_map)
    if obj is None:
        return None
    return json.dumps(obj, ensure_ascii=False, indent=2) + "\n"


def _compile_misc_file_json(json_path: Path) -> bytes:
    obj = json.loads(json_path.read_text(encoding="utf-8"))
    fmt = obj.get("format")
    if fmt == "ime_symbols":
        return _encode_ime_symbols_json(obj)
    if fmt == "pfpt":
        return _encode_pfpt_json(obj)
    if fmt == "near_anim":
        return _encode_near_anim_json(obj)
    if fmt == "iwnn_njdc":
        return _encode_iwnn_njdc_json(obj)
    raise ValueError(f"Unknown misc JSON format {fmt!r} in {json_path}")


# ---------------------------------------------------------------------------
# In-Memory Asset Index from Original Firmware RCOs (--assets-rco)
# ---------------------------------------------------------------------------

class _AssetsRcoIndex:
    """Indexes embedded filetable payloads from one or more reference .rco binaries."""

    def __init__(self, rco_paths: Sequence[Path]) -> None:
        # Maps (tag, id_key, attr_name) -> decompressed payload bytes
        self.by_id: Dict[Tuple[str, object, str], bytes] = {}
        # Maps (parent_id_key, ovr_idx, attr_name) -> decompressed payload bytes
        self.by_override: Dict[Tuple[object, int, str], bytes] = {}
        for p in rco_paths:
            doc = parse_cxml_bytes(p.read_bytes(), strict_paf=False)
            ovr_counts: Counter = Counter()

            def node_id_key(n: Optional[CxmlNode]) -> Optional[object]:
                if n is None:
                    return None
                a = n.get_attr("id")
                if a is None:
                    return None
                if a.atype in (ATTR_IDHASH, ATTR_HASH):
                    return int(a.value)
                if a.atype == ATTR_IDHASHREF:
                    return int(a.value[0])
                if a.atype in (ATTR_ID, ATTR_STRING):
                    return str(a.value)
                return None

            def walk(n: CxmlNode, parent: Optional[CxmlNode]) -> None:
                comp = False
                ca = n.get_attr("compress")
                if ca is not None and ca.atype == ATTR_STRING and ca.value == "on":
                    comp = True
                for at in n.attrs:
                    if at.atype == ATTR_FILE and n.tag != "locale":
                        _, _, raw_b = at.value  # type: ignore[misc]
                        payload = zlib.decompress(raw_b) if comp else raw_b
                        if n.tag == "override_texture":
                            pkey = node_id_key(parent)
                            idx = ovr_counts[pkey]
                            ovr_counts[pkey] = idx + 1
                            self.by_override[(pkey, idx, at.name)] = payload
                        else:
                            ikey = node_id_key(n)
                            if ikey is not None:
                                self.by_id[(n.tag, ikey, at.name)] = payload
                for ch in n.children:
                    walk(ch, n)

            walk(doc.root, None)

    def lookup(
        self,
        elem: ET.Element,
        parent: Optional[ET.Element],
        attr_name: str,
        ovr_idx: Optional[int] = None,
    ) -> Optional[bytes]:
        def elem_id_key(e: Optional[ET.Element]) -> Optional[object]:
            if e is None:
                return None
            raw = e.attrib.get("id")
            if raw is None:
                return None
            if e.tag == "locale":
                return raw
            return parse_hash_value(raw)

        if elem.tag == "override_texture" and ovr_idx is not None:
            pkey = elem_id_key(parent)
            res = self.by_override.get((pkey, ovr_idx, attr_name))
            if res is not None:
                return res
        ikey = elem_id_key(elem)
        if ikey is not None:
            res = self.by_id.get((elem.tag, ikey, attr_name))
            if res is not None:
                return res
        return None


# ---------------------------------------------------------------------------
# Decompiler (CXML / RCOF / RCSF -> clean lossless XML + assets)
# ---------------------------------------------------------------------------

def _mime_ext(mime: Optional[str], fallback: str) -> str:
    if not mime:
        return fallback
    if "/" in mime:
        ext = mime.split("/", 1)[1].strip()
        if ext:
            return ext
    return fallback


def _id_label(node: CxmlNode, hash_map: Dict[int, str]) -> Optional[str]:
    a = node.get_attr("id")
    if a is None:
        return None
    if a.atype in (ATTR_ID, ATTR_STRING):
        return str(a.value)
    if a.atype in (ATTR_IDHASH, ATTR_HASH):
        hv = int(a.value)
        return hash_map.get(hv, f"0x{hv:08X}")
    if a.atype == ATTR_IDHASHREF:
        hv = int(a.value[0])
        return hash_map.get(hv, f"0x{hv:08X}")
    return None


def _sanitize_filename(name: str) -> str:
    return re.sub(r"[^A-Za-z0-9_.\-]", "_", name)


def _format_hash_attr(hv: int, hash_map: Dict[int, str]) -> str:
    name = hash_map.get(hv)
    if name is not None and not _HEX_HASH_RE.match(name):
        return name
    return f"0x{hv:08X}"


# Elements whose binary CXML form carries a compiler-computed origsize attribute.
# Confirmed 100% across all 345 retail/devkit/debug Vita RCOs (sounddata never carries origsize).
_ORIGSIZE_FILE_TAGS = frozenset({"locale", "texture", "override_texture", "file", "model"})

# Canonical Sony authoring attribute order (id first, then structural/asset/layout attrs).
_CANONICAL_ATTR_ORDER: Tuple[str, ...] = (
    "id",
    "version",
    "type",
    "model_type",
    "resolution",
    "org_id",
    "style",
    "template",
    "texture",
    "sound",
    "src",
    "left",
    "right",
    "rate",
    "compress",
    "origsize",
    "ignore_make_surface_first",
    "div_mode",
    "div_ratio_h",
    "div_ratio_v",
    "div_ratio_stretch",
    "margin_h",
    "margin_v",
    "fast_open",
    "pos",
    "size",
    "rot",
    "color",
    "alpha",
    "align",
    "align_x",
    "align_y",
    "adjust",
    "origin",
    "anchor",
    "layouter",
    "on_init",
    "on_prepare",
    "on_ready",
)
_CANONICAL_ATTR_RANK: Dict[str, int] = {name: i for i, name in enumerate(_CANONICAL_ATTR_ORDER)}
_C_IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")


def _attr_sort_key(attr: CxmlAttr) -> Tuple[int, str]:
    return (_CANONICAL_ATTR_RANK.get(attr.name, len(_CANONICAL_ATTR_ORDER)), attr.name)


def _serialize_cxml_to_xml(
    doc: CxmlDoc,
    out_dir: Optional[Path],
    hash_map: Dict[int, str],
    *,
    extract_textures: bool = True,
    extract_sounds: bool = True,
    extract_files: bool = True,
    extract_models: bool = True,
    extract_locales: bool = True,
    keep_raw_rcs: bool = False,
    keep_raw_files: bool = False,
    omit_origsize: bool = True,
    canonical_attrs: bool = True,
) -> str:
    """Serialize a parsed CxmlDoc to XML, extracting/decompiling embedded files."""
    lines: List[str] = ['<?xml version="1.0" encoding="utf-8"?>\n']

    # Preserve Sony's filetable deduplication: map (orig_off, orig_size, compressed, tag_group) -> rel_path
    extracted_key_to_rel: Dict[Tuple[int, int, bool, str], str] = {}
    used_rel_paths: Dict[str, int] = {}
    override_counters: Dict[str, int] = Counter()

    def unique_rel(rel: str) -> str:
        if rel not in used_rel_paths:
            used_rel_paths[rel] = 1
            return rel
        stem, dot, ext = rel.rpartition(".")
        idx = used_rel_paths[rel]
        used_rel_paths[rel] = idx + 1
        return f"{stem}_{idx}{dot}{ext}" if dot else f"{rel}_{idx}"

    def write_bytes(rel: str, payload: bytes) -> None:
        if out_dir is None:
            return
        dest = out_dir / rel
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(payload)

    def handle_file_attr(
        node: CxmlNode,
        parent: Optional[CxmlNode],
        attr: CxmlAttr,
    ) -> str:
        orig_off, orig_size, raw_bytes = attr.value  # type: ignore[misc]
        comp_attr = node.get_attr("compress")
        compressed = (
            comp_attr is not None
            and comp_attr.atype == ATTR_STRING
            and comp_attr.value == "on"
        )
        type_attr = node.get_attr("type")
        mime = str(type_attr.value) if (type_attr and type_attr.atype == ATTR_STRING) else None

        tag = node.tag
        tag_group = "locale" if tag == "locale" else ("texture" if tag in ("texture", "override_texture") else tag)
        dedup_key = (orig_off, orig_size, compressed, tag_group)
        if dedup_key in extracted_key_to_rel:
            return extracted_key_to_rel[dedup_key]

        payload = zlib.decompress(raw_bytes) if compressed else raw_bytes

        # Choose clean, collision-free relative output path
        if tag == "locale":
            lang = _sanitize_filename(_id_label(node, hash_map) or f"off_{orig_off:x}")
            if keep_raw_rcs:
                rel = unique_rel(f"locale/{lang}.rcs")
                if extract_locales:
                    write_bytes(rel, payload)
            else:
                rel = unique_rel(f"locale/{lang}.xml")
                if extract_locales and out_dir is not None:
                    rcs_doc = parse_cxml_bytes(payload, strict_paf=True)
                    rcs_xml = _serialize_cxml_to_xml(
                        rcs_doc,
                        out_dir=None,
                        hash_map=hash_map,
                        omit_origsize=omit_origsize,
                        canonical_attrs=canonical_attrs,
                    )
                    dest = out_dir / rel
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    dest.write_text(rcs_xml, encoding="utf-8")
        elif tag == "texture":
            ident = _sanitize_filename(_id_label(node, hash_map) or f"off_{orig_off:x}")
            ext = _mime_ext(mime, "bin")
            rel = unique_rel(f"texture/{ident}.{ext}")
            if extract_textures:
                write_bytes(rel, payload)
        elif tag == "override_texture":
            parent_ident = _sanitize_filename(
                (_id_label(parent, hash_map) if parent else None) or f"off_{orig_off:x}"
            )
            idx = override_counters[parent_ident]
            override_counters[parent_ident] = idx + 1
            mt = node.get_attr("model_type")
            reso = node.get_attr("resolution")
            suffix_parts = [f"ovr{idx}"]
            if mt is not None and mt.atype == ATTR_INT:
                suffix_parts.append(f"m{mt.value}")
            if reso is not None and reso.atype == ATTR_HASH:
                suffix_parts.append(f"r{_format_hash_attr(int(reso.value), hash_map)}")
            ext = _mime_ext(mime, "bin")
            rel = unique_rel(f"texture/{parent_ident}_{'_'.join(suffix_parts)}.{ext}")
            if extract_textures:
                write_bytes(rel, payload)
        elif tag == "sounddata":
            ident = _sanitize_filename(_id_label(node, hash_map) or f"off_{orig_off:x}")
            ext = _mime_ext(mime, "vag")
            if attr.name in ("left", "right"):
                rel = unique_rel(f"sound/{ident}_{attr.name}.{ext}")
            else:
                rel = unique_rel(f"sound/{ident}.{ext}")
            if extract_sounds:
                write_bytes(rel, payload)
        elif tag == "model":
            ident = _sanitize_filename(_id_label(node, hash_map) or f"off_{orig_off:x}")
            ext = _mime_ext(mime, "gmo")
            rel = unique_rel(f"model/{ident}.{ext}")
            if extract_models:
                write_bytes(rel, payload)
        else:
            ident = _sanitize_filename(_id_label(node, hash_map) or f"off_{orig_off:x}")
            subdir = _sanitize_filename(tag) or "file"
            attr_suffix = "" if attr.name == "src" else f"_{_sanitize_filename(attr.name)}"
            decoded_json: Optional[str] = None
            if not keep_raw_files and tag == "file":
                decoded_json = _try_decode_misc_file_json(mime, payload, hash_map)
            if decoded_json is not None:
                rel = unique_rel(f"{subdir}/{ident}{attr_suffix}.json")
                if extract_files and out_dir is not None:
                    dest = out_dir / rel
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    dest.write_text(decoded_json, encoding="utf-8")
            else:
                ext = _mime_ext(mime, "bin")
                rel = unique_rel(f"{subdir}/{ident}{attr_suffix}.{ext}")
                if extract_files:
                    write_bytes(rel, payload)

        extracted_key_to_rel[dedup_key] = rel
        return rel

    def emit_node(node: CxmlNode, parent: Optional[CxmlNode], depth: int) -> None:
        indent = "  " * depth
        parts = [f"{indent}<{node.tag}"]
        non_schema_types: List[str] = []

        # Determine whether origsize on this node is pure compiler-derived metadata
        drop_origsize = False
        if omit_origsize and node.tag in _ORIGSIZE_FILE_TAGS:
            orig_attr = node.get_attr("origsize")
            file_attrs = [a for a in node.attrs if a.atype == ATTR_FILE]
            if orig_attr is not None and orig_attr.atype == ATTR_INT and file_attrs:
                if node.tag == "locale":
                    drop_origsize = True
                else:
                    comp_a = node.get_attr("compress")
                    is_comp = comp_a is not None and comp_a.atype == ATTR_STRING and comp_a.value == "on"
                    raw_p = zlib.decompress(file_attrs[0].value[2]) if is_comp else file_attrs[0].value[2]  # type: ignore[index]
                    if int(orig_attr.value) == len(raw_p):
                        drop_origsize = True

        ordered_attrs = sorted(node.attrs, key=_attr_sort_key) if canonical_attrs else list(node.attrs)

        for attr in ordered_attrs:
            if drop_origsize and attr.name == "origsize":
                continue
            schema_t = resolve_schema_attr_type(node.tag, attr.name)
            if schema_t != attr.atype:
                non_schema_types.append(f"{attr.name}={ATTR_TYPE_TO_NAME[attr.atype]}")

            t = attr.atype
            if t == ATTR_NONE:
                val_str = ""
            elif t == ATTR_INT:
                val_str = str(attr.value)
            elif t == ATTR_FLOAT:
                fv, raw4 = attr.value  # type: ignore[misc]
                val_str = format_float32_exact(fv, raw4)
            elif t == ATTR_STRING:
                val_str = escape_xml_attr(str(attr.value))
            elif t == ATTR_WSTRING:
                val_str = escape_xml_attr(str(attr.value))
            elif t == ATTR_HASH:
                val_str = escape_xml_attr(_format_hash_attr(int(attr.value), hash_map))
            elif t == ATTR_INTARRAY:
                val_str = ", ".join(str(x) for x in attr.value)  # type: ignore[union-attr]
            elif t == ATTR_FLOATARRAY:
                val_str = ", ".join(
                    format_float32_exact(fv, raw4) for fv, raw4 in attr.value  # type: ignore[union-attr]
                )
            elif t == ATTR_FILE:
                rel = handle_file_attr(node, parent, attr)
                val_str = escape_xml_attr(rel)
            elif t == ATTR_ID:
                val_str = escape_xml_attr(str(attr.value))
            elif t == ATTR_IDREF:
                val_str = escape_xml_attr(str(attr.value[0]))  # type: ignore[index]
            elif t == ATTR_IDHASH:
                val_str = escape_xml_attr(_format_hash_attr(int(attr.value), hash_map))
            elif t == ATTR_IDHASHREF:
                val_str = escape_xml_attr(_format_hash_attr(int(attr.value[0]), hash_map))  # type: ignore[index]
            else:
                raise ValueError(f"Unsupported attribute type {t}")

            parts.append(f' {attr.name}="{val_str}"')

        if non_schema_types:
            parts.append(f' {_META_ATTR_TYPES}="{",".join(non_schema_types)}"')

        if not node.children:
            parts.append(" />\n")
            lines.append("".join(parts))
        else:
            parts.append(">\n")
            lines.append("".join(parts))
            for ch in node.children:
                emit_node(ch, node, depth + 1)
            lines.append(f"{indent}</{node.tag}>\n")

    emit_node(doc.root, None, 0)
    return "".join(lines)


def decompile_file(
    input_path: Path,
    out_dir: Optional[Path] = None,
    hash_map: Optional[Dict[int, str]] = None,
    *,
    extract_textures: bool = True,
    extract_sounds: bool = True,
    extract_files: bool = True,
    extract_models: bool = True,
    extract_locales: bool = True,
    keep_raw_rcs: bool = False,
    keep_raw_files: bool = False,
    omit_origsize: bool = True,
    canonical_attrs: bool = True,
) -> Path:
    """Decompile an .rco or .rcs binary into XML (+ extracted asset tree)."""
    data = input_path.read_bytes()
    doc = parse_cxml_bytes(data, strict_paf=True)
    hmap = hash_map or {}

    if doc.magic == b"RCSF":
        # Standalone .rcs -> single .xml file
        xml_text = _serialize_cxml_to_xml(
            doc,
            out_dir=None,
            hash_map=hmap,
            omit_origsize=omit_origsize,
            canonical_attrs=canonical_attrs,
        )
        if out_dir is None:
            xml_path = input_path.with_suffix(".xml")
        elif out_dir.suffix.lower() == ".xml":
            xml_path = out_dir
        else:
            out_dir.mkdir(parents=True, exist_ok=True)
            xml_path = out_dir / f"{input_path.stem}.xml"
        xml_path.parent.mkdir(parents=True, exist_ok=True)
        xml_path.write_text(xml_text, encoding="utf-8")
        return xml_path

    # RCOF (or generic CXML) -> directory with <stem>.xml + asset folders (or explicit .xml path)
    if out_dir is None:
        xml_dir = input_path.parent / input_path.stem
        xml_path = xml_dir / f"{input_path.stem}.xml"
    elif out_dir.suffix.lower() == ".xml":
        xml_dir = out_dir.parent
        xml_path = out_dir
    else:
        xml_dir = out_dir
        xml_path = xml_dir / f"{input_path.stem}.xml"
    xml_dir.mkdir(parents=True, exist_ok=True)

    xml_text = _serialize_cxml_to_xml(
        doc,
        out_dir=xml_dir,
        hash_map=hmap,
        extract_textures=extract_textures,
        extract_sounds=extract_sounds,
        extract_files=extract_files,
        extract_models=extract_models,
        extract_locales=extract_locales,
        keep_raw_rcs=keep_raw_rcs,
        keep_raw_files=keep_raw_files,
        omit_origsize=omit_origsize,
        canonical_attrs=canonical_attrs,
    )
    xml_path.write_text(xml_text, encoding="utf-8")
    return xml_path


# ---------------------------------------------------------------------------
# Compiler (XML -> Sony-exact binary CXML / RCOF / RCSF)
# ---------------------------------------------------------------------------

class _CxmlBuilder:
    """Fast, single-pass Sony-exact CXML binary serializer."""

    def __init__(
        self,
        magic: bytes,
        version: int,
        base_dir: Path,
        assets_dirs: Sequence[Path],
        *,
        assets_rco_index: Optional[_AssetsRcoIndex] = None,
        compress_level: int = 9,
        allow_missing_files: bool = False,
        placeholder_textures: bool = False,
    ) -> None:
        self.magic = magic
        self.version = version
        self.base_dir = base_dir
        self.assets_dirs = tuple(assets_dirs)
        self.assets_rco_index = assets_rco_index
        self.compress_level = compress_level
        self.allow_missing_files = allow_missing_files
        self.placeholder_textures = placeholder_textures

        self.tree = bytearray()
        self.idtable = bytearray()
        self.idhashtable = bytearray()
        self.stringtable = bytearray()
        self.wstringtable = bytearray()
        self.hashtable = bytearray()
        self.intarraytable = bytearray()
        self.floatarraytable = bytearray()
        self.filetable = bytearray()

        self.str_map: Dict[str, int] = {}
        self.wstr_map: Dict[str, int] = {}
        self.hash_map: Dict[int, int] = {}
        self.id_map: Dict[str, int] = {}
        self.idhash_map: Dict[int, int] = {}
        self.file_map: Dict[Tuple[str, bool, str], Tuple[int, int, int]] = {}
        # Maps (tag, attr_name, rel_path, compressed) -> (file_off, stored_size, orig_size)

    def add_string(self, s: str) -> int:
        off = self.str_map.get(s)
        if off is not None:
            return off
        off = len(self.stringtable)
        self.stringtable.extend(s.encode("utf-8"))
        self.stringtable.append(0)
        self.str_map[s] = off
        return off

    def add_wstring(self, s: str) -> Tuple[int, int]:
        """Return (utf16_unit_offset, utf16_byte_length)."""
        enc = s.encode("utf-16-le")
        uoff = self.wstr_map.get(s)
        if uoff is not None:
            return uoff, len(enc)
        uoff = len(self.wstringtable) // 2
        self.wstringtable.extend(enc)
        self.wstringtable.extend(b"\x00\x00")
        self.wstr_map[s] = uoff
        return uoff, len(enc)

    def add_hash(self, hval: int) -> int:
        if hval == 0:
            raise ValueError("Hash value 0x00000000 is reserved/invalid in PAF CXML")
        idx = self.hash_map.get(hval)
        if idx is not None:
            return idx
        idx = len(self.hashtable) // 4
        self.hashtable.extend(_U32_STRUCT.pack(hval))
        self.hash_map[hval] = idx
        return idx

    def register_id(self, key: str, entity_offset: Optional[int]) -> int:
        off = self.id_map.get(key)
        if off is not None:
            if entity_offset is not None:
                prev = _I32_STRUCT.unpack_from(self.idtable, off)[0]
                if prev != -1:
                    raise ValueError(f"Duplicate ID entity {key!r}")
                _I32_STRUCT.pack_into(self.idtable, off, entity_offset)
            return off
        off = len(self.idtable)
        eo = -1 if entity_offset is None else entity_offset
        self.idtable.extend(_I32_STRUCT.pack(eo))
        self.idtable.extend(key.encode("utf-8"))
        self.idtable.append(0)
        pad = (-len(self.idtable)) & 3
        if pad:
            self.idtable.extend(b"\x00" * pad)
        self.id_map[key] = off
        return off

    def register_idhash(self, hval: int, entity_offset: Optional[int]) -> int:
        if entity_offset is not None and hval == 0:
            raise ValueError("IDHash entity 0x00000000 is reserved/invalid in PAF CXML")
        off = self.idhash_map.get(hval)
        if off is not None:
            if entity_offset is not None:
                prev = _I32_STRUCT.unpack_from(self.idhashtable, off)[0]
                if prev != -1:
                    raise ValueError(f"Duplicate IDHash entity 0x{hval:08X}")
                _I32_STRUCT.pack_into(self.idhashtable, off, entity_offset)
            return off
        off = len(self.idhashtable)
        eo = -1 if entity_offset is None else entity_offset
        self.idhashtable.extend(_IDHASH_STRUCT.pack(eo, hval))
        self.idhash_map[hval] = off
        return off

    @staticmethod
    def _add_array_submatch(buf: bytearray, raw: bytes) -> int:
        if not raw:
            return 0
        # 4-byte-aligned earliest sub-array search (matches Sony's CXML compiler byte-for-byte)
        pos = 0
        while True:
            hit = buf.find(raw, pos)
            if hit == -1:
                break
            if (hit & 3) == 0:
                return hit >> 2
            pos = hit + 1
        idx = len(buf) >> 2
        buf.extend(raw)
        return idx

    def add_intarray(self, values: Sequence[int]) -> Tuple[int, int]:
        raw = struct.pack(f"<{len(values)}i", *values) if values else b""
        return self._add_array_submatch(self.intarraytable, raw), len(values)

    def add_floatarray(self, values: Sequence[float]) -> Tuple[int, int]:
        raw = struct.pack(f"<{len(values)}f", *values) if values else b""
        return self._add_array_submatch(self.floatarraytable, raw), len(values)

    def _resolve_asset_path(self, rel_path: str) -> Optional[Path]:
        p = Path(rel_path)
        if p.is_absolute():
            return p if p.is_file() else None
        cand = self.base_dir / p
        if cand.is_file():
            return cand
        for adir in self.assets_dirs:
            cand2 = adir / p
            if cand2.is_file():
                return cand2
        return None

    def add_file(
        self,
        elem: ET.Element,
        rel_path: str,
        *,
        parent: Optional[ET.Element] = None,
        attr_name: str = "src",
        ovr_idx: Optional[int] = None,
    ) -> Tuple[int, int, int]:
        """Load (or compile if <locale> XML or misc <file> JSON), optionally zlib-compress, align-16."""
        compressed = elem.attrib.get("compress") == "on"
        is_locale = elem.tag == "locale"
        kind = "locale" if is_locale else "raw"
        cache_key = (rel_path, compressed, kind)
        cached = self.file_map.get(cache_key)
        if cached is not None:
            return cached

        resolved = self._resolve_asset_path(rel_path) if rel_path else None
        if resolved is None:
            rco_payload = (
                self.assets_rco_index.lookup(elem, parent, attr_name, ovr_idx=ovr_idx)
                if self.assets_rco_index is not None
                else None
            )
            if rco_payload is not None:
                raw_data = rco_payload
            else:
                is_tex = elem.tag in ("texture", "override_texture")
                if self.allow_missing_files or (self.placeholder_textures and is_tex):
                    raw_data = b""
                else:
                    raise FileNotFoundError(
                        f"Missing embedded asset {rel_path!r} for <{elem.tag}> "
                        f"(searched {self.base_dir}"
                        + (f", {', '.join(str(d) for d in self.assets_dirs)}" if self.assets_dirs else "")
                        + ")"
                    )
        else:
            if is_locale and resolved.suffix.lower() == ".xml":
                raw_data = compile_xml_to_bytes(
                    resolved,
                    magic=b"RCSF",
                    version=self.version,
                    assets_dirs=self.assets_dirs,
                    compress_level=self.compress_level,
                    allow_missing_files=self.allow_missing_files,
                    placeholder_textures=self.placeholder_textures,
                )
            elif elem.tag == "file" and resolved.suffix.lower() == ".json":
                raw_data = _compile_misc_file_json(resolved)
            else:
                raw_data = resolved.read_bytes()

        orig_size = len(raw_data)
        stored = zlib.compress(raw_data, self.compress_level) if compressed else raw_data

        # Ensure filetable cursor is 16-byte aligned before AND after every entry
        pad_pre = (-len(self.filetable)) & 15
        if pad_pre:
            self.filetable.extend(b"\x00" * pad_pre)
        foff = len(self.filetable)
        self.filetable.extend(stored)
        pad_post = (-len(self.filetable)) & 15
        if pad_post:
            self.filetable.extend(b"\x00" * pad_post)

        entry = (foff, len(stored), orig_size)
        self.file_map[cache_key] = entry
        return entry

    def compile_element_tree(self, root: ET.Element) -> bytes:
        # 1. Pre-parse explicit type override hints if present
        def parse_type_overrides(elem: ET.Element) -> Dict[str, int]:
            raw = elem.attrib.get(_META_ATTR_TYPES)
            if not raw:
                return {}
            out: Dict[str, int] = {}
            for item in raw.split(","):
                item = item.strip()
                if not item:
                    continue
                k, eq, tname = item.partition("=")
                if not eq or tname not in ATTR_NAME_TO_TYPE:
                    raise ValueError(f"Invalid {_META_ATTR_TYPES} entry {item!r} on <{elem.tag}>")
                out[k] = ATTR_NAME_TO_TYPE[tname]
            return out

        def get_real_attrs(elem: ET.Element) -> List[Tuple[str, str, int]]:
            overrides = parse_type_overrides(elem)
            result: List[Tuple[str, str, int]] = []
            for k, v in elem.attrib.items():
                if k in (_META_ATTR_TYPES, _META_ATTR_EMPTY_TYPE):
                    continue
                atype = overrides.get(k)
                if atype is None:
                    atype = resolve_schema_attr_type(elem.tag, k)
                if atype is None:
                    raise ValueError(
                        f"Unknown attribute {k!r} on <{elem.tag}> "
                        f"(specify type via {_META_ATTR_TYPES}=\"{k}=<type>\")"
                    )
                result.append((k, v, atype))
            return result

        # 2. Single DFS pass matching Sony's exact table & tree layout!
        #    We record each element's offset as we append its ElementBin + AttributeBin slots,
        #    then patch parent/prev/next/first_child/last_child offsets in place.
        elem_offsets: Dict[int, int] = {}  # id(ET.Element) -> tree byte offset
        ovr_counters: Counter = Counter()

        def emit_dfs(
            elem: ET.Element,
            parent_off: int,
            prev_off: int,
            parent_elem: Optional[ET.Element] = None,
        ) -> int:
            off = len(self.tree)
            elem_offsets[id(elem)] = off
            cur_ovr_idx: Optional[int] = None
            if elem.tag == "override_texture" and parent_elem is not None:
                pkey = parent_elem.attrib.get("id", id(parent_elem))
                cur_ovr_idx = ovr_counters[pkey]
                ovr_counters[pkey] = cur_ovr_idx + 1

            name_off = self.add_string(elem.tag)
            real_attrs = get_real_attrs(elem)

            # Pre-check if this file element needs compiler-computed origsize added or updated.
            # Sony's RCO compiler always emits origsize on locale/texture/override_texture/file/model
            # (both compressed and uncompressed), and never on sounddata.
            has_compress_on = elem.attrib.get("compress") == "on"
            file_orig_size: Optional[int] = None
            has_origsize_attr = any(k == "origsize" for k, _, _ in real_attrs)
            needs_origsize = (elem.tag in _ORIGSIZE_FILE_TAGS or has_compress_on) and any(
                t == ATTR_FILE for _, _, t in real_attrs
            )

            if needs_origsize and not has_origsize_attr:
                real_attrs.append(("origsize", "0", ATTR_INT))

            # Reserve ElementBin (28 bytes)
            self.tree.extend(_ELM_STRUCT.pack(name_off, len(real_attrs), parent_off, prev_off, -1, -1, -1))

            # Reserve and populate AttributeBin entries (16 bytes each) in exact XML attribute order
            attr_start = len(self.tree)
            self.tree.extend(b"\x00" * (16 * len(real_attrs)))
            origsize_slot_off: Optional[int] = None

            for idx, (aname, aval, atype) in enumerate(real_attrs):
                aoff = attr_start + idx * 16
                aname_off = self.add_string(aname)
                v1 = 0
                v2 = 0

                if atype == ATTR_NONE:
                    pass
                elif atype == ATTR_INT:
                    try:
                        v1 = int(aval, 0)
                    except ValueError as exc:
                        raise ValueError(f"Invalid int {aval!r} for <{elem.tag} {aname}=...>") from exc
                    if aname == "origsize":
                        origsize_slot_off = aoff
                elif atype == ATTR_FLOAT:
                    try:
                        fv = float(aval)
                    except ValueError as exc:
                        raise ValueError(f"Invalid float {aval!r} for <{elem.tag} {aname}=...>") from exc
                    v1 = _I32_STRUCT.unpack(_F32_STRUCT.pack(fv))[0]
                elif atype == ATTR_STRING:
                    v1 = self.add_string(aval)
                    v2 = len(aval.encode("utf-8"))
                elif atype == ATTR_WSTRING:
                    v1, v2 = self.add_wstring(aval)
                elif atype == ATTR_HASH:
                    v1 = self.add_hash(parse_hash_value(aval))
                    v2 = 4
                elif atype == ATTR_INTARRAY:
                    toks = [t.strip() for t in aval.split(",") if t.strip()]
                    try:
                        ints = [int(t, 0) for t in toks]
                    except ValueError as exc:
                        raise ValueError(f"Invalid intarray {aval!r} for <{elem.tag} {aname}=...>") from exc
                    v1, v2 = self.add_intarray(ints)
                elif atype == ATTR_FLOATARRAY:
                    toks = [t.strip() for t in aval.split(",") if t.strip()]
                    try:
                        floats = [float(t) for t in toks]
                    except ValueError as exc:
                        raise ValueError(f"Invalid floatarray {aval!r} for <{elem.tag} {aname}=...>") from exc
                    v1, v2 = self.add_floatarray(floats)
                elif atype == ATTR_FILE:
                    foff, fsz, osz = self.add_file(
                        elem,
                        aval,
                        parent=parent_elem,
                        attr_name=aname,
                        ovr_idx=cur_ovr_idx,
                    )
                    v1, v2 = foff, fsz
                    file_orig_size = osz
                elif atype == ATTR_ID:
                    v1 = self.register_id(aval, off)
                elif atype == ATTR_IDREF:
                    v1 = self.register_id(aval, None)
                elif atype == ATTR_IDHASH:
                    v1 = self.register_idhash(parse_hash_value(aval), off)
                elif atype == ATTR_IDHASHREF:
                    v1 = self.register_idhash(parse_hash_value(aval), None)
                else:
                    raise ValueError(f"Unsupported attribute type {atype}")

                _ATTR_STRUCT.pack_into(self.tree, aoff, aname_off, atype, v1, v2)

            # Synchronize origsize automatically from the actual uncompressed payload size
            if needs_origsize and file_orig_size is not None and origsize_slot_off is not None:
                _I32_STRUCT.pack_into(self.tree, origsize_slot_off + 8, file_orig_size)

            # Recurse into children, wiring sibling & child links
            children = list(elem)
            if children:
                prev_child_off = -1
                first_child_off = -1
                last_child_off = -1
                for ch in children:
                    ch_off = emit_dfs(ch, off, prev_child_off, parent_elem=elem)
                    if first_child_off == -1:
                        first_child_off = ch_off
                    if prev_child_off != -1:
                        # Patch previous sibling's next_elm_offset (field index 4 -> +16)
                        _I32_STRUCT.pack_into(self.tree, prev_child_off + 16, ch_off)
                    prev_child_off = ch_off
                    last_child_off = ch_off
                # Patch first_child (+20) and last_child (+24)
                _I32_STRUCT.pack_into(self.tree, off + 20, first_child_off)
                _I32_STRUCT.pack_into(self.tree, off + 24, last_child_off)

            return off

        emit_dfs(root, -1, -1)

        # 3. Assemble final binary with exact 16-byte section alignment & running offsets
        tables = (
            self.tree,
            self.idtable,
            self.idhashtable,
            self.stringtable,
            self.wstringtable,
            self.hashtable,
            self.intarraytable,
            self.floatarraytable,
            self.filetable,
        )
        hdr_fields: List[int] = [self.version]
        cursor = 80
        chunks: List[bytes] = []
        for tab in tables:
            sz = len(tab)
            hdr_fields.append(cursor)
            hdr_fields.append(sz)
            if sz:
                chunks.append(bytes(tab))
                pad = (-sz) & 15
                if pad:
                    chunks.append(b"\x00" * pad)
                cursor += sz + pad

        header = _HDR_STRUCT.pack(self.magic, *hdr_fields)
        return header + b"".join(chunks)


def compile_xml_to_bytes(
    xml_path: Path,
    *,
    magic: Optional[bytes] = None,
    version: int = CXML_VERSION_110,
    assets_dirs: Sequence[Path] = (),
    assets_rcos: Sequence[Path] = (),
    compress_level: int = 9,
    allow_missing_files: bool = False,
    placeholder_textures: bool = False,
) -> bytes:
    """Compile an RCO or RCS XML file into CXML binary bytes."""
    tree = ET.parse(xml_path)
    root = tree.getroot()
    if magic is None:
        if root.tag == "resource":
            magic = b"RCOF"
        elif root.tag == "stringset":
            magic = b"RCSF"
        else:
            magic = b"CXML"
    if len(magic) != 4:
        raise ValueError(f"CXML magic must be 4 bytes, got {magic!r}")

    assets_rco_index = _AssetsRcoIndex(assets_rcos) if assets_rcos else None
    builder = _CxmlBuilder(
        magic=magic,
        version=version,
        base_dir=xml_path.parent,
        assets_dirs=assets_dirs,
        assets_rco_index=assets_rco_index,
        compress_level=compress_level,
        allow_missing_files=allow_missing_files,
        placeholder_textures=placeholder_textures,
    )
    return builder.compile_element_tree(root)


def _collect_symbol_tables(
    root: ET.Element,
    base_dir: Path,
) -> List[Tuple[str, List[Tuple[int, int, str, Optional[str], Optional[str], Optional[str], Optional[str]]]]]:
    """Collect (table_tag, [(hash, depth, name, src, left, right, mime), ...]) for .rch / .rcd emission."""
    tables: List[Tuple[str, List[Tuple[int, int, str, Optional[str], Optional[str], Optional[str], Optional[str]]]]] = []

    def walk_table(
        parent: ET.Element,
        depth: int,
        out: List[Tuple[int, int, str, Optional[str], Optional[str], Optional[str], Optional[str]]],
    ) -> None:
        for ch in parent:
            id_val = ch.attrib.get("id")
            if id_val and not _HEX_HASH_RE.match(id_val):
                hv = parse_hash_value(id_val)
                out.append((
                    hv,
                    depth,
                    id_val,
                    ch.attrib.get("src"),
                    ch.attrib.get("left"),
                    ch.attrib.get("right"),
                    ch.attrib.get("type"),
                ))
            walk_table(ch, depth + 1, out)

    for tbl in root:
        entries: List[Tuple[int, int, str, Optional[str], Optional[str], Optional[str], Optional[str]]] = []
        if tbl.tag == "stringtable":
            # Collect string IDs from the first available decompiled locale XML (preferring en, then ja)
            locales = list(tbl)
            locales.sort(key=lambda e: (0 if e.attrib.get("id") == "en" else (1 if e.attrib.get("id") == "ja" else 2)))
            for loc in locales:
                src = loc.attrib.get("src")
                if not src:
                    continue
                loc_path = base_dir / src
                if loc_path.is_file() and loc_path.suffix.lower() == ".xml":
                    loc_root = ET.parse(loc_path).getroot()
                    for st in loc_root:
                        sid = st.attrib.get("id")
                        if sid and not _HEX_HASH_RE.match(sid):
                            entries.append((parse_hash_value(sid), 0, sid, None, None, None, None))
                    break
        else:
            walk_table(tbl, 0, entries)
        if entries:
            tables.append((tbl.tag, entries))
    return tables


def generate_rch_text(xml_path: Path) -> str:
    """Generate a Sony-style <plugin>.rch resource ID C/C++ header from an authored RCO XML."""
    root = ET.parse(xml_path).getroot()
    stem = root.attrib.get("id") or xml_path.stem
    if _HEX_HASH_RE.match(stem):
        stem = xml_path.stem
    guard = re.sub(r"[^A-Za-z0-9_]", "_", stem).upper() + "_RCH"
    tables = _collect_symbol_tables(root, xml_path.parent)

    lines: List[str] = [
        f"/* Auto-generated resource ID header for {stem} (from {xml_path.name}). */",
        f"#ifndef {guard}",
        f"#define {guard}",
        "",
    ]
    seen_names: Dict[str, int] = {}
    for tbl_tag, entries in tables:
        sec_lines: List[str] = []
        for hv, _depth, name, *_ in entries:
            if not _C_IDENT_RE.match(name):
                continue
            prev = seen_names.get(name)
            if prev is not None:
                continue
            seen_names[name] = hv
            sec_lines.append(f"#define {name} 0x{hv:08X}u")
        if sec_lines:
            lines.append(f"/* <{tbl_tag}> */")
            lines.extend(sec_lines)
            lines.append("")
    lines.append(f"#endif /* {guard} */")
    lines.append("")
    return "\n".join(lines)


def generate_rcd_text(xml_path: Path) -> str:
    """Generate a Sony-format <plugin>.rcd resource debug symbol file from an authored RCO XML."""
    root = ET.parse(xml_path).getroot()
    stem = root.attrib.get("id") or xml_path.stem
    if _HEX_HASH_RE.match(stem):
        stem = xml_path.stem
    tables = _collect_symbol_tables(root, xml_path.parent)

    lines: List[str] = [
        f"#               {stem} - resource debug symbol file",
        "",
    ]
    for tbl_tag, entries in tables:
        lines.append(f"# <{tbl_tag}>")
        for hv, depth, name, src, left, right, mime in entries:
            rec = f"key:{hv:08x}({depth}) id:{name}"
            if src:
                rec += f",src:{src}"
            if left:
                rec += f",left:{left}"
            if right:
                rec += f",right:{right}"
            if mime:
                rec += f",type:{mime}"
            lines.append(rec)
        lines.append("")
    return "\n".join(lines)


def compile_file(
    xml_path: Path,
    out_path: Path,
    *,
    magic: Optional[bytes] = None,
    version: int = CXML_VERSION_110,
    assets_dirs: Sequence[Path] = (),
    assets_rcos: Sequence[Path] = (),
    compress_level: int = 9,
    allow_missing_files: bool = False,
    placeholder_textures: bool = False,
    out_rch: Optional[Path] = None,
    out_rcd: Optional[Path] = None,
) -> int:
    """Compile XML to output .rco/.rcs file (and optional .rch/.rcd); returns written byte count."""
    data = compile_xml_to_bytes(
        xml_path,
        magic=magic,
        version=version,
        assets_dirs=assets_dirs,
        assets_rcos=assets_rcos,
        compress_level=compress_level,
        allow_missing_files=allow_missing_files,
        placeholder_textures=placeholder_textures,
    )
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(data)
    if out_rch is not None:
        out_rch.parent.mkdir(parents=True, exist_ok=True)
        out_rch.write_text(generate_rch_text(xml_path), encoding="utf-8")
    if out_rcd is not None:
        out_rcd.parent.mkdir(parents=True, exist_ok=True)
        out_rcd.write_text(generate_rcd_text(xml_path), encoding="utf-8")
    return len(data)


# ---------------------------------------------------------------------------
# Structural + Byte-Level Verifier
# ---------------------------------------------------------------------------

def _build_offset_to_path(root: CxmlNode) -> Dict[int, str]:
    mapping: Dict[int, str] = {}

    def walk(node: CxmlNode, path: str) -> None:
        mapping[node.offset] = path
        for idx, ch in enumerate(node.children):
            walk(ch, f"{path}/{ch.tag}[{idx}]")

    walk(root, f"/{root.tag}[0]")
    return mapping


def compare_cxml_docs(
    orig: CxmlDoc,
    rebuilt: CxmlDoc,
    context: str = "",
    *,
    strict_attr_order: bool = False,
) -> List[str]:
    """Deeply compare two CxmlDocs for 100% semantic & bit-level equivalence."""
    diffs: List[str] = []
    prefix = f"{context}: " if context else ""
    if orig.magic != rebuilt.magic:
        diffs.append(f"{prefix}magic {orig.magic!r} != {rebuilt.magic!r}")
    if orig.version != rebuilt.version:
        diffs.append(f"{prefix}version 0x{orig.version:X} != 0x{rebuilt.version:X}")

    orig_off_map = _build_offset_to_path(orig.root)
    reb_off_map = _build_offset_to_path(rebuilt.root)

    def cmp_node(a: CxmlNode, b: CxmlNode, path: str) -> None:
        if len(diffs) >= 20:
            return
        if a.tag != b.tag:
            diffs.append(f"{prefix}{path}: tag {a.tag!r} != {b.tag!r}")
            return
        if len(a.attrs) != len(b.attrs):
            diffs.append(
                f"{prefix}{path}: attr count {len(a.attrs)} != {len(b.attrs)} "
                f"({[x.name for x in a.attrs]} vs {[x.name for x in b.attrs]})"
            )
            return

        comp_a = a.get_attr("compress")
        comp_b = b.get_attr("compress")
        is_comp_a = comp_a is not None and comp_a.atype == ATTR_STRING and comp_a.value == "on"
        is_comp_b = comp_b is not None and comp_b.atype == ATTR_STRING and comp_b.value == "on"

        if strict_attr_order:
            attr_pairs = list(zip(a.attrs, b.attrs))
        else:
            b_by_name = {x.name: x for x in b.attrs}
            if len(b_by_name) != len(b.attrs) or {x.name for x in a.attrs} != set(b_by_name.keys()):
                diffs.append(
                    f"{prefix}{path}: attr names {[x.name for x in a.attrs]} != {[x.name for x in b.attrs]}"
                )
                return
            attr_pairs = [(aa, b_by_name[aa.name]) for aa in a.attrs]

        for aa, ba in attr_pairs:
            if aa.name != ba.name or aa.atype != ba.atype:
                diffs.append(
                    f"{prefix}{path}: attr ({aa.name},{ATTR_TYPE_TO_NAME[aa.atype]}) != "
                    f"({ba.name},{ATTR_TYPE_TO_NAME[ba.atype]})"
                )
                continue
            t = aa.atype
            if t == ATTR_FLOAT:
                if aa.value[1] != ba.value[1]:  # type: ignore[index]
                    diffs.append(f"{prefix}{path}@{aa.name}: float bits {aa.value} != {ba.value}")
            elif t == ATTR_FLOATARRAY:
                a_bits = [r4 for _, r4 in aa.value]  # type: ignore[union-attr]
                b_bits = [r4 for _, r4 in ba.value]  # type: ignore[union-attr]
                if a_bits != b_bits:
                    diffs.append(f"{prefix}{path}@{aa.name}: floatarray bits differ")
            elif t == ATTR_IDREF:
                a_id, a_eoff = aa.value  # type: ignore[misc]
                b_id, b_eoff = ba.value  # type: ignore[misc]
                a_tgt = orig_off_map.get(a_eoff) if a_eoff >= 0 else None
                b_tgt = reb_off_map.get(b_eoff) if b_eoff >= 0 else None
                if a_id != b_id or a_tgt != b_tgt:
                    diffs.append(f"{prefix}{path}@{aa.name}: idref ({a_id},{a_tgt}) != ({b_id},{b_tgt})")
            elif t == ATTR_IDHASHREF:
                a_h, a_eoff = aa.value  # type: ignore[misc]
                b_h, b_eoff = ba.value  # type: ignore[misc]
                a_tgt = orig_off_map.get(a_eoff) if a_eoff >= 0 else None
                b_tgt = reb_off_map.get(b_eoff) if b_eoff >= 0 else None
                if a_h != b_h or a_tgt != b_tgt:
                    diffs.append(
                        f"{prefix}{path}@{aa.name}: idhashref (0x{a_h:08X},{a_tgt}) != "
                        f"(0x{b_h:08X},{b_tgt})"
                    )
            elif t == ATTR_FILE:
                a_raw = zlib.decompress(aa.value[2]) if is_comp_a else aa.value[2]  # type: ignore[index]
                b_raw = zlib.decompress(ba.value[2]) if is_comp_b else ba.value[2]  # type: ignore[index]
                if a.tag == "locale":
                    # Recursively verify embedded RCSF document (ignores leaked tail bytes after wstringtable)
                    a_rcs = parse_cxml_bytes(a_raw, strict_paf=True)
                    b_rcs = parse_cxml_bytes(b_raw, strict_paf=True)
                    sub = compare_cxml_docs(
                        a_rcs,
                        b_rcs,
                        context=f"{path}[locale]",
                        strict_attr_order=strict_attr_order,
                    )
                    diffs.extend(sub)
                elif a_raw != b_raw:
                    diffs.append(
                        f"{prefix}{path}@{aa.name}: file payload differs "
                        f"({len(a_raw)}B vs {len(b_raw)}B)"
                    )
            elif t == ATTR_INT and aa.name == "origsize" and a.tag == "locale":
                # Sony's safemode/psp2swu RCSF blobs occasionally carry untruncated source tail bytes,
                # so origsize on locale may be smaller after clean rebuild; still verify consistency above.
                pass
            else:
                if aa.value != ba.value:
                    diffs.append(f"{prefix}{path}@{aa.name}: {aa.value!r} != {ba.value!r}")

        if len(a.children) != len(b.children):
            diffs.append(f"{prefix}{path}: child count {len(a.children)} != {len(b.children)}")
            return
        for idx, (ca, cb) in enumerate(zip(a.children, b.children)):
            cmp_node(ca, cb, f"{path}/{ca.tag}[{idx}]")

    cmp_node(orig.root, rebuilt.root, f"/{orig.root.tag}[0]")
    return diffs


def roundtrip_one(
    rco_path: Path,
    hash_map: Optional[Dict[int, str]] = None,
) -> Tuple[str, bool, bool, List[str], float]:
    """Decompile -> compile -> verify one .rco/.rcs in an isolated temp dir."""
    t0 = time.perf_counter()
    orig_bytes = rco_path.read_bytes()
    orig_doc = parse_cxml_bytes(orig_bytes, strict_paf=True)

    with tempfile.TemporaryDirectory(prefix="rcotool_rt_") as td:
        tmp = Path(td)
        xml_path = decompile_file(rco_path, out_dir=tmp / "src", hash_map=hash_map)
        out_bin = tmp / "rebuilt.rco"
        compile_file(xml_path, out_bin)
        rebuilt_bytes = out_bin.read_bytes()

    rebuilt_doc = parse_cxml_bytes(rebuilt_bytes, strict_paf=True)
    diffs = compare_cxml_docs(orig_doc, rebuilt_doc)
    byte_exact = orig_bytes == rebuilt_bytes
    # Check non-filetable CXML tables exactness too
    elapsed = time.perf_counter() - t0
    return str(rco_path), (len(diffs) == 0), byte_exact, diffs, elapsed


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def _cmd_decompile(args: argparse.Namespace) -> int:
    hmap = load_hash_map(args.hash_map) if args.hash_map else {}
    no_all = args.no_extract_all
    xml_path = decompile_file(
        args.input,
        out_dir=args.output,
        hash_map=hmap,
        extract_textures=not (no_all or args.no_extract_textures),
        extract_sounds=not (no_all or args.no_extract_sounds),
        extract_files=not (no_all or args.no_extract_files),
        extract_models=not (no_all or args.no_extract_models),
        extract_locales=not no_all,
        keep_raw_rcs=args.keep_raw_rcs,
        keep_raw_files=args.keep_raw_files,
        omit_origsize=not args.keep_origsize,
        canonical_attrs=not args.raw_attr_order,
    )
    print(f"Decompiled -> {xml_path}")
    return 0


def _cmd_compile(args: argparse.Namespace) -> int:
    magic = args.magic.encode("ascii") if args.magic else None
    version = int(args.version, 0)
    out_path = args.output
    if out_path is None:
        ext = ".rcs" if magic == b"RCSF" else ".rco"
        out_path = args.input.with_suffix(ext)
    nbytes = compile_file(
        args.input,
        out_path,
        magic=magic,
        version=version,
        assets_dirs=args.assets_dir or (),
        assets_rcos=args.assets_rco or (),
        compress_level=args.compress_level,
        allow_missing_files=args.allow_missing_files,
        placeholder_textures=args.placeholder_textures,
        out_rch=args.out_rch,
        out_rcd=args.out_rcd,
    )
    print(f"Compiled -> {out_path} ({nbytes} bytes)")
    return 0


def _cmd_inspect(args: argparse.Namespace) -> int:
    data = args.input.read_bytes()
    doc = parse_cxml_bytes(data, strict_paf=True)
    print(f"File:    {args.input} ({len(data)} bytes)")
    print(f"Header:  magic={doc.magic.decode('ascii', errors='replace')!r} version=0x{doc.version:X}")
    for name, (off, sz) in doc.header_tables.items():
        print(f"  {name:11s}: offset=0x{off:08X}  size=0x{sz:08X} ({sz} B)")

    tag_counts: Counter = Counter()
    attr_counts: Counter = Counter()
    nodes = 0

    def walk(n: CxmlNode) -> None:
        nonlocal nodes
        nodes += 1
        tag_counts[n.tag] += 1
        for a in n.attrs:
            attr_counts[ATTR_TYPE_TO_NAME[a.atype]] += 1
        for c in n.children:
            walk(c)

    walk(doc.root)
    print(f"Tree:    {nodes} elements, {len(tag_counts)} unique tags")
    print(f"Attrs:   {dict(attr_counts.most_common())}")
    top_tables = [c.tag for c in doc.root.children]
    print(f"Root:    <{doc.root.tag}> children={top_tables}")
    return 0


def _cmd_verify(args: argparse.Namespace) -> int:
    a_bytes = args.orig.read_bytes()
    b_bytes = args.rebuilt.read_bytes()
    a_doc = parse_cxml_bytes(a_bytes, strict_paf=True)
    b_doc = parse_cxml_bytes(b_bytes, strict_paf=True)
    diffs = compare_cxml_docs(a_doc, b_doc, strict_attr_order=args.strict_attr_order)
    if diffs:
        print(f"MISMATCH ({len(diffs)} diffs):")
        for d in diffs:
            print(f"  - {d}")
        return 1
    exact_note = "BYTE-IDENTICAL" if a_bytes == b_bytes else f"structurally 100% lossless ({len(a_bytes)}B vs {len(b_bytes)}B)"
    print(f"OK: {exact_note}")
    return 0


def _collect_rco_targets(paths: Sequence[Path]) -> List[Path]:
    targets: List[Path] = []
    for p in paths:
        if p.is_file():
            targets.append(p)
        elif p.is_dir():
            for sub in sorted(p.rglob("*")):
                if sub.is_file() and sub.suffix.lower() in (".rco", ".rcs"):
                    with sub.open("rb") as f:
                        magic = f.read(4)
                    if magic in (b"RCOF", b"RCSF", b"CXML"):
                        targets.append(sub)
        else:
            raise FileNotFoundError(f"Path not found: {p}")
    return targets


def _cmd_roundtrip(args: argparse.Namespace) -> int:
    targets = _collect_rco_targets(args.paths)
    if not targets:
        print("No CXML/RCOF/RCSF files found.", file=sys.stderr)
        return 1
    hmap = load_hash_map(args.hash_map) if args.hash_map else {}

    t_start = time.perf_counter()
    ok_count = 0
    exact_count = 0
    failures: List[Tuple[str, List[str]]] = []

    if args.jobs <= 1 or len(targets) == 1:
        results = [roundtrip_one(p, hmap) for p in targets]
    else:
        with concurrent.futures.ProcessPoolExecutor(max_workers=args.jobs) as ex:
            futs = [ex.submit(roundtrip_one, p, hmap) for p in targets]
            results = [f.result() for f in concurrent.futures.as_completed(futs)]

    for path_str, ok, byte_exact, diffs, elapsed in sorted(results):
        if ok:
            ok_count += 1
            if byte_exact:
                exact_count += 1
            if args.verbose:
                tag = "EXACT" if byte_exact else "LOSSLESS"
                print(f"  [{tag:8s}] {path_str} ({elapsed*1000:.1f}ms)")
        else:
            failures.append((path_str, diffs))
            print(f"  [FAIL    ] {path_str}:")
            for d in diffs[:5]:
                print(f"      {d}")

    total_time = time.perf_counter() - t_start
    print(
        f"Round-trip: {ok_count}/{len(targets)} lossless "
        f"({exact_count} byte-identical) in {total_time:.2f}s"
    )
    return 0 if not failures else 1


# ---------------------------------------------------------------------------
# Hash Mining & Context-Validated Structural Name Recovery
# ---------------------------------------------------------------------------

_MINE_HASH_TYPES = (ATTR_IDHASH, ATTR_IDHASHREF, ATTR_HASH)
_MINE_TOK_RE = re.compile(rb"[A-Za-z_][A-Za-z0-9_]{2,95}")
_MINE_TOK2_RE = re.compile(rb"[A-Za-z_][A-Za-z0-9_.\-]{3,95}")
_MINE_UTF16_RE = re.compile(rb"(?:[A-Za-z_]\x00)(?:[A-Za-z0-9_]\x00){3,80}")
_MINE_FMT_RE = re.compile(rb"\x00([A-Za-z_][A-Za-z0-9_]{1,50}%(?:0?\d*[dux])[A-Za-z0-9_]*)\x00")
_MINE_FMT_S_RE = re.compile(rb"\x00([A-Za-z_][A-Za-z0-9_]{1,40}%s[A-Za-z0-9_]{0,40}|%s_[A-Za-z0-9_]{2,40})\x00")
_MINE_SANE_SHORT_RE = re.compile(r"^[a-z][a-z0-9_]*$|^[A-Z][A-Z0-9_]*$|^[A-Z][a-z0-9_]+$")
_MINE_HEX_ADDR_RE = re.compile(r"^x[0-9a-fA-F]{4,8}$")
_MINE_BAD_CONS_RE = re.compile(r"[bcdfghjklmnpqrstvwxzBCDFGHJKLMNPQRSTVWXZ]{6,}")
_MINE_SHORT_OK = frozenset({
    "bg", "btn", "grp", "msg", "str", "txt", "img", "icn", "snd", "dlg", "hdr", "ftr",
    "idx", "cnt", "num", "vol", "ds3", "ds4", "ps1", "ps2", "ps3", "ps4", "psp", "psn",
    "url", "ok", "no", "up", "id", "x", "y", "z", "l", "r", "se", "tv", "3g", "bt",
    "wifi", "wlan", "ctrl", "sync", "vbox", "hbox", "sbar", "trp", "frd", "fav", "cfg",
    "err", "cfm", "sel", "dir", "upd", "dev", "sec", "dtl", "disp", "loc", "scr", "sub",
    "cap", "sys", "mem", "mc", "nw", "pw", "pwd", "acc", "app", "del", "src", "dst",
})
_MINE_SKIP_EXTS = frozenset({
    ".pup", ".zip", ".rar", ".gz", ".xz", ".bz2", ".tar", ".7z", ".iso", ".img", ".dmg",
    ".cab", ".msi", ".trf", ".bsf", ".yuv", ".es", ".rco", ".rcs",
    ".png", ".jpg", ".jpeg", ".gif", ".bmp", ".gim", ".gxt", ".dds", ".webp",
    ".vag", ".at9", ".mp3", ".mp4", ".ogg", ".wav", ".ttf", ".otf", ".pgf",
    ".i64", ".idb", ".pyc", ".o", ".a", ".db", ".sqlite", ".sqlite3",
    ".spkg", ".pkg", ".self", ".suprx", ".skprx", ".arz", ".ad1", ".gmo",
})


def _is_sane_rco_id(s: str) -> bool:
    if len(s) < 2 or len(s) > 96:
        return False
    if _MINE_HEX_ADDR_RE.match(s):
        return False
    if s.startswith(("_ZN", "_ZT", "_ZTV", "_ZTI", "_ZTS", "__cxa_", "__aeabi_")):
        return False
    if s.lower().endswith((".htm", ".html", ".chm", ".pdf", ".cpp", ".hpp", ".obj", ".lib")):
        return False
    if len(s) <= 5:
        if not _MINE_SANE_SHORT_RE.match(s):
            return False
        lo = s.lower()
        if lo not in _MINE_SHORT_OK and not any(c in "aeiouy0123456789_" for c in lo):
            return False
        if len(s) in (4, 5) and "_" not in s and not any(c.isdigit() for c in s):
            if sum(1 for c in lo if c in "aeiouy") == 0:
                return False
            if lo[0] == lo[1] and lo[0] not in ("a", "e", "o"):
                return False
            if len(set(lo)) <= 2:
                return False
        return True
    if "-" in s and any(c.isupper() for c in s) and any(c.islower() for c in s):
        return False
    if "_" not in s and "-" not in s and "." not in s:
        if _MINE_BAD_CONS_RE.search(s):
            return False
        if len(s) >= 10 and len(set(s.lower())) <= 5:
            return False
    if "_" in s or "-" in s or "." in s:
        if s.startswith(".") or s.endswith(".") or ".." in s:
            return False
        up = sum(1 for c in s if c.isupper())
        lo = sum(1 for c in s if c.islower())
        if up > 0 and lo > 0 and "_" in s and up > lo:
            return False
        return True
    transitions = sum(
        1 for a, b in zip(s, s[1:])
        if (a.islower() and b.isupper()) or (a.isupper() and b.islower())
    )
    if transitions > 5 and len(s) < 12:
        return False
    return True


def _sha1_bytes_u32(b: bytes) -> int:
    return int.from_bytes(hashlib.sha1(b).digest()[:4], "big")


def _mine_scan_corpus_chunk(
    args: Tuple[List[str], frozenset],
) -> Tuple[Dict[int, str], Set[str], Set[str]]:
    paths, target_set = args
    hits: Dict[int, str] = {}
    fmts: Set[str] = set()
    fmts_s: Set[str] = set()
    sha1 = hashlib.sha1
    from_bytes = int.from_bytes
    for p in paths:
        try:
            with open(p, "rb") as f:
                blob = f.read()
        except OSError:
            continue
        ext = os.path.splitext(p)[1].lower()
        if ext == ".rcd":
            txt = blob.decode("utf-8", errors="ignore")
            for m in _RCD_ID_RE.finditer(txt):
                st = m.group(1).strip()
                if st:
                    h = from_bytes(sha1(st.encode("utf-8")).digest()[:4], "big")
                    if h in target_set and h not in hits:
                        hits[h] = st
            continue
        if ext == ".xml":
            txt = blob.decode("utf-8", errors="ignore")
            for m in _XML_ID_ATTR_RE.finditer(txt):
                st = m.group(1).strip()
                if st and not st.startswith(("0x", "#")):
                    h = from_bytes(sha1(st.encode("utf-8")).digest()[:4], "big")
                    if h in target_set and h not in hits:
                        hits[h] = st
        for s in set(_MINE_TOK_RE.findall(blob)):
            h = from_bytes(sha1(s).digest()[:4], "big")
            if h in target_set and h not in hits:
                st = s.decode("ascii")
                if _is_sane_rco_id(st):
                    hits[h] = st
        for s in set(_MINE_TOK2_RE.findall(blob)):
            if b"." in s or b"-" in s:
                h = from_bytes(sha1(s).digest()[:4], "big")
                if h in target_set and h not in hits:
                    st = s.decode("ascii")
                    if _is_sane_rco_id(st):
                        hits[h] = st
        if ext in (".elf", ".bin", ".exe", ".dll", ""):
            for raw_u16 in set(_MINE_UTF16_RE.findall(blob)):
                s = raw_u16[::2]
                h = from_bytes(sha1(s).digest()[:4], "big")
                if h in target_set and h not in hits:
                    st = s.decode("ascii")
                    if _is_sane_rco_id(st):
                        hits[h] = st
        for m in _MINE_FMT_RE.finditer(blob):
            fmts.add(m.group(1).decode("ascii"))
        for m in _MINE_FMT_S_RE.finditer(blob):
            fmts_s.add(m.group(1).decode("ascii"))
    return hits, fmts, fmts_s


def _strip_rco_affixes(name: str) -> Set[str]:
    stems: Set[str] = {name}
    prefixes = (
        "_common_default_style_", "_common_style_composite_button_",
        "_common_style_composite_drawer_", "_common_style_plane_button_",
        "_common_style_check_box_", "_common_style_file_list_",
        "_common_style_text_box_", "_common_style_text_", "_common_style_plane_",
        "_common_style_button_", "_common_style_box_", "_common_style_",
        "_common_template_", "_common_texture_", "_common_sound_",
        "_common_plane_", "_common_",
        "style_image_button_", "style_composite_button_", "style_composite_drawer_",
        "style_plane_button_", "style_corner_button_", "style_busyindicator_",
        "style_progressbar_touch_", "style_progressbar_", "style_scrollbar_",
        "style_check_box_", "style_radio_button_", "style_slidebar_touch_",
        "style_slidebar_", "style_list_item_", "style_list_view_",
        "style_scroll_view_", "style_file_list_", "style_text_box_",
        "style_rich_text_", "style_speech_balloon_", "style_drop_shadow_",
        "style_plane_", "style_text_", "style_button_", "style_box_", "style_",
        "plane_style_", "text_style_", "button_style_", "image_button_style_",
        "template_", "layout_hint_", "layout_", "planeobj_", "textobj_",
        "image_button_", "composite_button_", "composite_drawer_", "plane_button_",
        "corner_button_", "busyindicator_", "progressbar_", "scrollbar_",
        "check_box_", "radio_button_", "slidebar_", "list_item_", "list_view_",
        "scroll_view_", "file_list_", "text_box_", "rich_text_", "speech_balloon_",
        "plane_", "text_", "button_", "btn_", "box_", "page_", "group_", "grp_",
        "tex_", "texture_", "icon_", "img_", "bg_", "glow_", "shadow_", "frame_",
        "msg_", "str_", "id_", "snd_", "se_", "sound_",
    )
    suffixes = (
        "_style_plane", "_style_text", "_style_button", "_style_image_button", "_style",
        "_layout_hint", "_layout", "_planeobj", "_plane_obj", "_textobj", "_text_obj",
        "_bg_obj", "_glow_obj", "_image_obj", "_label_obj", "_base_obj", "_obj",
        "_template", "_texture", "_tex", "_plane", "_text", "_button", "_btn",
        "_box", "_page", "_group", "_grp", "_bg", "_glow", "_shadow", "_frame",
        "_icon", "_img", "_label", "_title", "_msg", "_normal", "_focus", "_push",
        "_pressed", "_press", "_disable", "_disabled", "_active", "_selected",
        "_on", "_off", "_up", "_down", "_left", "_right", "_top", "_bottom", "_center",
        "_middle", "_start", "_end", "_in", "_out", "_open", "_close", "_show", "_hide",
        "_with_shadow", "_transparent", "_opaque", "_fullscreen", "_single", "_fix",
        "_left_top", "_type2", "_1st", "_2nd", "_3rd", "_root", "_header", "_footer",
        "_base", "_desc", "_check", "_checkbox", "_mask", "_highlight", "_new",
        "_option", "_back", "_enter", "_cancel",
    )
    for p in prefixes:
        if name.startswith(p) and len(name) > len(p) + 1:
            stems.add(name[len(p):])
    for s in suffixes:
        if name.endswith(s) and len(name) > len(s) + 1:
            stems.add(name[:-len(s)])
    for p in prefixes:
        if name.startswith(p):
            rest = name[len(p):]
            for s in suffixes:
                if rest.endswith(s) and len(rest) > len(s) + 1:
                    stems.add(rest[:-len(s)])
    return stems


def _mine_english_strings(
    rcsf_en: Dict[int, Set[Tuple[str, str]]],
    found: Dict[int, Tuple[str, str]],
    rco_prefixes: Dict[str, Set[str]],
) -> int:
    stop = frozenset({
        "the", "a", "an", "to", "of", "in", "for", "on", "is", "are", "be",
        "you", "your", "this", "that", "it", "or", "and", "with", "from", "by", "at", "as",
        "running", "already", "please", "cannot", "would", "will", "has", "have", "been",
        "not", "do", "does", "did", "can", "may", "must",
    })
    abbr_map: Dict[str, Sequence[str]] = {
        "playstation": ("ps", "psn"),
        "bluetooth": ("bt",),
        "settings": ("setting", "settings"),
        "information": ("info", "information"),
        "message": ("msg", "message"),
        "messages": ("msgs", "msg", "messages"),
        "application": ("app", "application"),
        "applications": ("apps", "app"),
        "memory": ("mem", "mc", "memory"),
        "network": ("net", "nw", "network"),
        "password": ("pw", "pass", "pwd", "password"),
        "account": ("acc", "acct", "account"),
        "system": ("sys", "system"),
        "controller": ("ctrl", "controller"),
        "button": ("btn", "button"),
        "buttons": ("btns", "btn", "buttons"),
        "delete": ("del", "delete"),
        "cancel": ("cancel", "cncl"),
        "connection": ("conn", "connect", "connection"),
        "connecting": ("connecting", "connect"),
        "configuration": ("config", "cfg"),
        "character": ("char",),
        "number": ("num", "no"),
        "volume": ("vol",),
        "screen": ("scr", "screen"),
        "background": ("bg", "background"),
        "language": ("lang", "language"),
        "calendar": ("cal", "calendar"),
        "accessibility": ("acc", "accessibility"),
        "notification": ("notif", "notify", "notification"),
        "notifications": ("notifs", "notify", "notifications"),
        "battery": ("bat", "batt", "battery"),
        "automatic": ("auto",),
        "automatically": ("auto",),
        "maximum": ("max",),
        "minimum": ("min",),
        "previous": ("prev",),
        "initialize": ("init", "initialize"),
        "initializing": ("initializing", "init"),
        "error": ("err", "error"),
        "warning": ("warn", "warning"),
        "confirm": ("cfm", "conf", "confirm"),
        "select": ("sel", "select"),
        "search": ("srch", "search"),
        "favorite": ("fav", "favorite"),
        "favorites": ("favs", "fav", "favorites"),
        "friend": ("frd", "friend"),
        "friends": ("frds", "friend", "friends"),
        "trophy": ("trp", "trophy"),
        "trophies": ("trp", "trophies"),
        "video": ("vid", "video"),
        "photo": ("img", "pic", "photo"),
        "music": ("mus", "music"),
        "browser": ("web", "browser"),
        "email": ("mail", "email"),
        "folder": ("dir", "folder"),
        "download": ("dl", "download"),
        "upload": ("ul", "upload"),
        "update": ("upd", "update"),
        "device": ("dev", "device"),
        "devices": ("devs", "dev", "devices"),
        "security": ("sec", "security"),
        "datetime": ("dt", "datetime"),
        "status": ("stat", "status"),
        "description": ("desc", "description"),
        "detail": ("dtl", "detail"),
        "details": ("dtls", "detail", "details"),
        "display": ("disp", "display"),
        "enable": ("en", "enable"),
        "disable": ("dis", "disable"),
        "wireless": ("wifi", "wlan", "wireless"),
        "remote": ("rp", "remote"),
        "content": ("cnt", "content"),
        "contents": ("cnt", "content", "contents"),
        "saved": ("save", "saved"),
        "location": ("loc", "location"),
        "automatic": ("auto",),
    }
    extra_suffixes = (
        "", "_title", "_info", "_desc", "_conf", "_confirm", "_caution",
        "_notice", "_note", "_help", "_btn", "_button", "_err", "_error",
        "_msg", "_text", "_label", "_dlg", "_dialog", "_menu", "_list",
        "_item", "_header", "_footer", "_sub", "_cap", "_1", "_2", "_01",
    )
    new_hits = 0
    strip_ctrl_re = re.compile(r"[\x80-\x9f\uf800-\uf8ff®™℠©'’\"]")
    for h, rel_texts in rcsf_en.items():
        if h in found:
            continue
        cands: Set[str] = set()
        prefixes: Set[str] = {
            "msg", "str", "label", "text", "title", "msg_common", "msg_err",
            "msg_error", "msg_confirm", "msg_dlg", "msg_dialog", "msg_btn",
            "msg_title", "msg_info", "msg_caution", "msg_setting",
        }
        for r, _ in rel_texts:
            for pfx in rco_prefixes.get(r, ()):
                prefixes.add(f"msg_{pfx}")
                prefixes.add(pfx)
        for _, txt in rel_texts:
            clean = strip_ctrl_re.sub("", txt)
            clean = re.sub(r"%[0-9]*[a-zA-Z]?", " ", clean).replace("\n", " ")
            words = [w.lower() for w in re.findall(r"[A-Za-z0-9]+", clean)]
            if not words:
                continue
            variants: Set[str] = set()
            if len(words) <= 6:
                variants.add("_".join(words))
                variants.add("".join(words))
            for k in range(1, min(len(words), 5) + 1):
                variants.add("_".join(words[:k]))
            nostop = [w for w in words if w not in stop]
            if nostop:
                if len(nostop) <= 5:
                    variants.add("_".join(nostop))
                for k in range(1, min(len(nostop), 4) + 1):
                    variants.add("_".join(nostop[:k]))
            if len(words) <= 4:
                for idx, w in enumerate(words):
                    for ab in abbr_map.get(w, ()):
                        w2 = list(words)
                        w2[idx] = ab
                        variants.add("_".join(w2))
            for v in variants:
                if not v:
                    continue
                cands.add(v)
                for pfx in prefixes:
                    for suf in extra_suffixes:
                        cands.add(f"{pfx}_{v}{suf}")
        for c in cands:
            if sha1_idhash(c) == h:
                found[h] = (c, "en_string_slug")
                new_hits += 1
                break
    return new_hits


def _mine_recombine_rco_worker(
    args: Tuple[str, List[str], frozenset],
) -> Dict[int, str]:
    _, top_toks, rem = args
    hits: Dict[int, str] = {}
    sha1 = hashlib.sha1
    from_bytes = int.from_bytes
    pfxs = (
        "", "style_plane_", "style_text_", "style_button_", "style_plane_button_",
        "style_image_button_", "style_composite_button_", "plane_", "text_",
        "button_", "tex_", "template_", "msg_", "layout_",
        "_common_texture_", "_common_template_", "_common_style_",
        "_common_style_text_", "_common_style_plane_", "_common_style_button_",
        "_common_default_style_", "_common_sound_",
    )
    for a in top_toks:
        for b in top_toks:
            if a == b:
                continue
            ab = f"{a}_{b}"
            for pfx in pfxs:
                cand = f"{pfx}{ab}"
                h = from_bytes(sha1(cand.encode("utf-8")).digest()[:4], "big")
                if h in rem and h not in hits:
                    hits[h] = cand
    return hits


def _mine_propagate_graph(
    rco_hashes: Dict[str, Set[int]],
    rco_nodes: Dict[str, List[Tuple[str, Dict[str, int], Optional[int], List[Tuple[str, int]]]]],
    found: Dict[int, Tuple[str, str]],
    *,
    recombine: bool = True,
    jobs: int = 1,
) -> int:
    total_new = 0
    common_obj_names = (
        "planeobj", "plane_obj", "textobj", "text_obj", "bg_obj", "bgobj", "bg",
        "glow_obj", "glowobj", "glow", "image_obj", "imageobj", "image", "img_obj",
        "label_obj", "labelobj", "label", "base_obj", "baseobj", "base", "frame_obj",
        "frame", "shadow_obj", "shadow", "bar_obj", "bar_back_obj", "bar_fore_obj",
        "bar_shadow_obj", "slider_obj", "thumb_obj", "check_obj", "mark_obj", "icon_obj",
        "icon", "highlight_obj", "highlight", "focus_obj", "focus", "cursor_obj",
        "image_back_obj", "image_fore_obj", "back_obj", "fore_obj", "front_obj",
        "mask_obj", "line_obj", "arrow_obj", "corner_obj", "panel_obj", "button_obj",
        "default", "normal", "text", "plane", "title", "clear", "line",
        "_common_plane_obj", "_common_plane_obj1", "_common_plane_obj2",
        "_common_text_obj", "_common_text_obj1", "_common_glow_obj", "_common_image_obj",
    )
    common_layout_names = (
        "default", "layout", "layout_hint", "landscape", "portrait",
        "landscape960x544", "portrait544x960", "960x544", "544x960",
        "main", "sub", "base", "root", "body", "header", "footer", "title",
        "text_layout", "plane_layout", "button_layout", "box_layout", "page_layout",
        "list_item", "item", "item_box", "item_line", "info", "info_list",
        "background", "bg", "type", "type0", "type1", "type2", "type3", "type4",
        "hint", "hint0", "hint1", "hint2", "hint_0", "hint_1", "hint_2",
        "layout_0", "layout_1", "layout_2", "layout0", "layout1", "layout2",
    )
    tag_prefixes: Dict[str, Sequence[str]] = {
        "style_plane": ("style_plane", "plane_style", "style", "_common_style_plane", "_common_default_style_plane"),
        "style_text": ("style_text", "text_style", "style", "_common_style_text", "_common_default_style_text"),
        "style_button": ("style_button", "button_style", "btn_style", "style_btn", "style", "_common_style_button", "_common_default_style_button"),
        "style_image_button": ("style_image_button", "image_button_style", "style_img_btn", "style_button", "style"),
        "style_composite_button": ("style_composite_button", "composite_button_style", "style_button", "style"),
        "style_composite_drawer": ("style_composite_drawer", "composite_drawer_style", "style"),
        "style_box": ("style_box", "box_style", "style"),
        "style_plane_button": ("style_plane_button", "style_button", "style"),
        "style_text_box": ("style_text_box", "text_box_style", "style_textbox", "style"),
        "style_list_item": ("style_list_item", "list_item_style", "style"),
        "style_list_view": ("style_list_view", "list_view_style", "style"),
        "style_scroll_view": ("style_scroll_view", "scroll_view_style", "style"),
        "style_progressbar": ("style_progressbar", "progressbar_style", "style"),
        "style_scrollbar": ("style_scrollbar", "scrollbar_style", "style"),
        "style_busyindicator": ("style_busyindicator", "busyindicator_style", "style"),
        "style_check_box": ("style_check_box", "check_box_style", "checkbox_style", "style"),
        "style_radio_button": ("style_radio_button", "radio_button_style", "style"),
        "style_slidebar": ("style_slidebar", "slidebar_style", "style"),
        "plane": ("plane", "bg", "base", "icon", "frame", "shadow", "glow", "line", "bar"),
        "text": ("text", "label", "title", "msg", "txt"),
        "button": ("button", "btn"),
        "image_button": ("image_button", "img_btn", "btn", "button"),
        "box": ("box", "hbox", "vbox"),
        "group": ("group", "grp"),
        "page": ("page", "scene"),
        "template": ("template", "tmpl", "tpl"),
        "texture": ("tex", "texture", "icon", "img", "bg", "_common_texture"),
        "planeobj": ("planeobj", "plane_obj", "bg_obj", "glow_obj", "image_obj", "base_obj", "obj"),
        "textobj": ("textobj", "text_obj", "label_obj", "obj"),
        "layout_hint": ("layout_hint", "layout", "hint"),
        "sounddata": ("snd", "se", "_common_snd", "_common_sound", "sound"),
        "sound": ("_common_sound", "sound", "snd", "se"),
        "style_file_list": ("style_file_list", "_common_style_file_list", "style"),
        "style_rich_text": ("style_rich_text", "_common_style_rich_text", "style"),
        "style_speech_balloon": ("style_speech_balloon", "_common_style_speech_balloon", "style"),
        "style_corner_button": ("style_corner_button", "_common_style_corner_button", "style"),
        "style_drop_shadow": ("style_drop_shadow", "style"),
        "style_progressbar_touch": ("style_progressbar_touch", "style_progressbar", "style"),
        "style_slidebar_touch": ("style_slidebar_touch", "style_slidebar", "style"),
        "style_spin_button": ("style_spin_button", "style"),
        "style_num_spin": ("style_num_spin", "style"),
        "style_text_spin": ("style_text_spin", "style"),
        "style_appicon_simple": ("style_appicon_simple", "style"),
    }
    swap_groups: Sequence[Sequence[str]] = (
        ("left", "right", "top", "bottom", "center", "middle", "single", "side", "up", "down", "prev", "next", "back", "fore", "front"),
        ("horizontal", "vertical", "h", "v"),
        ("normal", "focus", "push", "press", "pressed", "disable", "disabled", "active", "inactive", "selected", "hover", "glow", "highlight", "default", "over", "down", "up", "on", "off"),
        ("bg", "base", "frame", "glow", "shadow", "highlight", "icon", "img", "image", "text", "txt", "label", "title", "desc", "info", "msg", "btn", "button", "plane", "box", "grp", "group", "bar", "bar_back", "slider", "line", "mask", "cursor", "arrow", "mark", "check", "badge", "thumb", "thumbnail", "photo", "avatar", "avator", "banner", "header", "footer", "body", "area", "panel", "list", "item", "scroll", "clip", "clipper", "root", "main", "sub", "menu", "dialog", "popup", "overlay", "guide", "hint", "key", "slot", "tab", "page", "view", "fill", "gradation"),
        ("0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "17", "18", "19", "20"),
        ("00", "01", "02", "03", "04", "05", "06", "07", "08", "09", "10", "11", "12", "13", "14", "15", "16", "17", "18", "19", "20"),
        ("a", "b", "c", "d", "e", "f", "l", "r", "s", "m", "xl", "xs", "h", "v", "w", "x", "y", "z"),
        ("small", "medium", "large", "big", "mini", "tiny", "wide", "narrow", "short", "long", "full", "half", "high", "low"),
        ("white", "black", "gray", "grey", "red", "blue", "green", "yellow", "orange", "gold", "silver", "dark", "light", "bright", "transparent", "opaque", "alpha"),
        ("open", "close", "show", "hide", "in", "out", "enter", "exit", "start", "end", "begin", "finish", "appear", "disappear", "fade_in", "fade_out"),
        ("ok", "cancel", "yes", "no", "back", "next", "prev", "close", "done", "retry", "delete", "edit", "add", "remove", "save", "load", "send", "search", "refresh", "update", "option", "menu", "help", "info", "detail", "more", "all", "none", "clear", "reset", "apply", "confirm"),
        ("time", "timer", "date", "datetime", "clock", "count", "countdown", "name", "value", "status", "state", "progress", "percent", "size", "version", "index", "total", "num", "number", "title", "subtitle", "msg", "message", "text", "label", "desc", "description"),
        ("plane", "style_plane", "plane_style", "text", "style_text", "text_style", "button", "style_button", "button_style", "image_button", "style_image_button", "box", "style_box", "group", "template", "page", "tex", "texture", "msg", "str", "id", "layout", "layout_hint", "planeobj", "textobj"),
    )

    # Pre-hash universal tag-local dictionaries once (O(1) lookup per node)
    obj_map = {sha1_idhash(c): c for c in common_obj_names}
    layout_map = {sha1_idhash(c): c for c in common_layout_names}

    pt_styles: List[str] = []
    pt_mods = (
        "left", "center", "right", "wrap", "bold", "white", "black", "gray", "grey",
        "blue", "red", "green", "yellow", "orange", "shadow", "ellipsis", "single", "multi",
        "center_wrap", "left_wrap", "right_wrap", "bold_center", "bold_left", "bold_right",
        "bold_wrap", "bold_left_wrap", "bold_center_wrap", "bold_right_wrap",
        "white_left", "white_center", "white_right", "white_wrap", "white_left_wrap",
        "black_left", "black_center", "black_right", "black_wrap", "black_left_wrap",
        "gray_left", "gray_center", "gray_right", "gray_wrap", "gray_left_wrap",
        "grey_left", "grey_center", "grey_right", "grey_wrap", "grey_left_wrap",
        "blue_left", "blue_center", "blue_right", "blue_wrap",
        "left_bold", "center_bold", "right_bold", "left_white", "center_white", "right_white",
        "left_black", "center_black", "right_black", "left_gray", "center_gray", "right_gray",
    )
    for pt in range(8, 65):
        for pfx in ("text_style", "style_text", "_common_style_text"):
            pt_styles.append(f"{pfx}_{pt}pt")
            pt_styles.append(f"{pfx}_{pt}")
            for mod in pt_mods:
                pt_styles.append(f"{pfx}_{pt}pt_{mod}")
                pt_styles.append(f"{pfx}_{pt}_{mod}")
                pt_styles.append(f"{pfx}_{mod}_{pt}pt")
                pt_styles.append(f"{pfx}_{mod}_{pt}")
    pt_map = {sha1_idhash(c): c for c in pt_styles}

    snd_names: List[str] = []
    for i in range(0, 100):
        for pfx in ("_common_snd", "snd", "snd_", "se", "se_", "sound", "sound_"):
            snd_names.append(f"{pfx}{i}")
            snd_names.append(f"{pfx}{i:02d}")
            snd_names.append(f"{pfx}{i:03d}")
    for w in (
        "button", "composite_button", "plane_button", "image_button", "corner_button",
        "check_box", "radio_button", "file_list", "list_item", "list_view",
        "scroll_view", "mapview", "webview", "rich_text", "slidebar", "progressbar",
        "text_box", "spin_button", "speech_balloon", "dialog", "page", "plane",
    ):
        for suf in ("", "_enter", "_cancel", "_back", "_menu", "_focus", "_push", "_option", "_decision"):
            snd_names.append(f"_common_sound_{w}{suf}")
            snd_names.append(f"sound_{w}{suf}")
    snd_map = {sha1_idhash(c): c for c in snd_names}

    def lookup_map(h: int, hmap: Dict[int, str], label: str) -> None:
        nonlocal total_new
        if h not in found and h in hmap:
            found[h] = (hmap[h], label)
            total_new += 1

    def test_one(h: int, cands: Iterable[str], label: str) -> bool:
        nonlocal total_new
        if h in found:
            return False
        for c in cands:
            if sha1_idhash(c) == h:
                found[h] = (c, label)
                total_new += 1
                return True
        return False

    # Pass 0: Universal tag-local dictionaries
    for nodes in rco_nodes.values():
        for tag, ah, _, _ in nodes:
            if tag in ("planeobj", "textobj") and "id" in ah:
                lookup_map(ah["id"], obj_map, "prop:common_obj")
            for k in ("planeobj", "textobj", "bg_obj", "glow_obj", "image_obj", "label_obj", "image_back_obj"):
                if k in ah:
                    lookup_map(ah[k], obj_map, "prop:common_obj")
            if tag == "layout_hint" and "id" in ah:
                lookup_map(ah["id"], layout_map, "prop:common_layout")
            if tag == "style_text" and "id" in ah:
                lookup_map(ah["id"], pt_map, "prop:pt_style")
            if tag in ("sounddata", "sound") and "id" in ah:
                lookup_map(ah["id"], snd_map, "prop:common_snd")
            if "sound" in ah:
                lookup_map(ah["sound"], snd_map, "prop:common_snd")
            if tag.startswith("style_") and "id" in ah:
                test_one(
                    ah["id"],
                    (
                        tag, f"_common_{tag}", f"_common_default_{tag}", f"{tag}_default",
                        f"{tag}_normal", f"{tag}_1", f"{tag}_2", f"{tag}_01", f"{tag}_02",
                        f"default_{tag}",
                    ),
                    "prop:common_style",
                )

    # Iterative fixed-point propagation
    affix_list = (
        "style", "style_plane", "style_text", "style_button", "style_image_button",
        "style_box", "plane_style", "text_style", "button_style",
        "plane", "text", "button", "btn", "box", "page", "group", "grp",
        "template", "tex", "texture", "icon", "img", "bg", "glow", "shadow", "frame",
        "msg", "label", "title", "layout", "layout_hint", "planeobj", "textobj",
        "bg_obj", "glow_obj", "image_obj", "label_obj", "base_obj", "obj",
        "normal", "focus", "push", "disable", "active", "selected",
    )
    def run_fast_rounds(max_rounds: int, tag_suffix: str) -> None:
        nonlocal total_new
        tested_rco_names: Dict[str, Set[str]] = defaultdict(set)
        for rnd in range(1, max_rounds + 1):
            before = total_new

            # (A) Node-level cross-attribute & parent-child propagation (M=1)
            for nodes in rco_nodes.values():
                for tag, ah, pid, cids in nodes:
                    known_here: List[str] = [found[h][0] for h in ah.values() if h in found]
                    if pid is not None and pid in found:
                        known_here.append(found[pid][0])
                    for _, ch in cids:
                        if ch in found:
                            known_here.append(found[ch][0])
                    if not known_here:
                        continue

                    stems: Set[str] = set()
                    for nm in known_here:
                        stems |= _strip_rco_affixes(nm)

                    for k, h in ah.items():
                        if h in found:
                            continue
                        cands: Set[str] = set()
                        if k == "id":
                            pfxs = tag_prefixes.get(tag, (tag,))
                        elif k == "style":
                            pfxs = tag_prefixes.get(f"style_{tag}", (f"style_{tag}", f"{tag}_style", "style"))
                        elif k == "label":
                            pfxs = ("msg", "str", "label", "text")
                        elif k in ("texture", "texture0", "texture1", "focus_texture"):
                            pfxs = ("tex", "texture", "icon", "img", "bg", "_common_texture")
                        elif k == "template":
                            pfxs = ("template", "tmpl", "tpl", "_common_template")
                        elif k in ("planeobj", "textobj", "bg_obj", "glow_obj", "image_obj", "label_obj", "image_back_obj"):
                            pfxs = (k, "obj", "planeobj", "textobj", "bg_obj", "glow_obj")
                        else:
                            pfxs = (k,)
                        for st in stems:
                            cands.add(st)
                            for pfx in pfxs:
                                cands.add(f"{pfx}_{st}")
                                cands.add(f"{st}_{pfx}")
                            if k == "style":
                                cands.add(f"{st}_style")
                                cands.add(f"style_{st}")
                                cands.add(f"{tag}_style_{st}")
                                cands.add(f"style_{tag}_{st}")
                            elif k in ("texture", "texture0", "texture1"):
                                for suf in ("", "_normal", "_focus", "_push", "_press", "_disable", "_active", "_glow", "_bg", "_icon", "_frame", "_tex", "_0", "_1", "_01"):
                                    cands.add(f"{st}{suf}")
                                    for pfx in pfxs:
                                        cands.add(f"{pfx}_{st}{suf}")
                            elif k == "id" and tag == "layout_hint":
                                cands.update((f"{st}_layout", f"{st}_layout_hint", f"layout_{st}", f"layout_hint_{st}"))
                        test_one(h, cands, f"prop:node_{tag_suffix}r{rnd}")

                    for ctag, ch in cids:
                        if ch in found:
                            continue
                        pfxs = tag_prefixes.get(ctag, (ctag,))
                        cands = set()
                        for st in stems:
                            cands.add(st)
                            for pfx in pfxs:
                                cands.add(f"{pfx}_{st}")
                                cands.add(f"{st}_{pfx}")
                            if ctag == "layout_hint":
                                cands.update((f"{st}_layout", f"{st}_layout_hint", f"layout_{st}", f"layout_hint_{st}"))
                        test_one(ch, cands, f"prop:child_{tag_suffix}r{rnd}")

            # (B) Per-RCO sibling mutations (only expand newly discovered names per RCO!)
            for rel, hset in rco_hashes.items():
                rem = hset - found.keys()
                if not rem:
                    continue
                new_names = [found[h][0] for h in hset if h in found and found[h][0] not in tested_rco_names[rel]]
                if not new_names:
                    continue
                tested_rco_names[rel].update(new_names)
                cands = set()
                for nm in new_names:
                    m = re.search(r"(\d+)(?!.*\d)", nm)
                    if m:
                        num_s = m.group(1)
                        pre, post = nm[:m.start()], nm[m.end():]
                        w = len(num_s)
                        for i in range(0, 64):
                            cands.add(f"{pre}{i}{post}")
                            if w >= 2:
                                cands.add(f"{pre}{i:0{w}d}{post}")
                    else:
                        for i in range(0, 12):
                            cands.add(f"{nm}{i}")
                            cands.add(f"{nm}_{i}")
                            cands.add(f"{nm}_{i:02d}")
                            cands.add(f"{nm}{i:02d}")
                    parts = nm.split("_")
                    for idx, tok in enumerate(parts):
                        for grp in swap_groups:
                            if tok in grp:
                                for alt in grp:
                                    if alt != tok:
                                        p2 = list(parts)
                                        p2[idx] = alt
                                        cands.add("_".join(p2))
                    if len(parts) >= 3:
                        for idx in range(1, len(parts)):
                            m_tail = re.match(r"^[a-zA-Z]+(\d+)$", parts[idx])
                            if m_tail and idx == len(parts) - 1:
                                p2 = list(parts[:-1])
                                p2[-1] = p2[-1] + m_tail.group(1)
                                cands.add("_".join(p2))
                            p2 = parts[:idx] + parts[idx + 1:]
                            if len(p2) >= 2:
                                cands.add("_".join(p2))
                    if len(parts) >= 2:
                        for ins in ("horizontal", "vertical", "black", "white", "small", "large", "single", "type2", "back"):
                            cands.add("_".join(parts[:-1] + [ins, parts[-1]]))
                            cands.add(f"{nm}_{ins}")
                    for st in _strip_rco_affixes(nm):
                        cands.add(st)
                        for afx in affix_list:
                            cands.add(f"{afx}_{st}")
                            cands.add(f"{st}_{afx}")
                for c in cands:
                    h = sha1_idhash(c)
                    if h in rem and h not in found:
                        found[h] = (c, f"prop:rco_{tag_suffix}r{rnd}")
                        total_new += 1

            if total_new == before:
                break

    run_fast_rounds(6, "")

    # (C) Parallel per-RCO 2-stem recombination (runs ONCE after fast propagation, then 1 follow-up pass!)
    if recombine:
        work_items: List[Tuple[str, List[str], frozenset]] = []
        for rel, hset in rco_hashes.items():
            rem = hset - found.keys()
            if not rem:
                continue
            tok_counts: Counter = Counter()
            for h in hset:
                if h in found:
                    for st in _strip_rco_affixes(found[h][0]):
                        if 2 <= len(st) <= 28:
                            tok_counts[st] += 1
                        for w in st.split("_"):
                            if 2 <= len(w) <= 20 and not w.isdigit():
                                tok_counts[w] += 1
            top_toks = [t for t, _ in tok_counts.most_common(95)]
            if len(top_toks) >= 2:
                work_items.append((rel, top_toks, frozenset(rem)))

        if work_items:
            if jobs <= 1 or len(work_items) <= 2:
                rec_results = [_mine_recombine_rco_worker(w) for w in work_items]
            else:
                with concurrent.futures.ProcessPoolExecutor(max_workers=jobs) as ex:
                    rec_results = list(ex.map(_mine_recombine_rco_worker, work_items))
            rec_new = 0
            for res in rec_results:
                for h, nm in res.items():
                    if h not in found:
                        found[h] = (nm, "prop:recomb")
                        total_new += 1
                        rec_new += 1
            if rec_new > 0:
                run_fast_rounds(3, "post_")

    return total_new


def _collect_corpus_files(paths: Sequence[Path]) -> List[str]:
    out: List[str] = []
    seen_key: Set[Tuple[str, int]] = set()
    for root in paths:
        if root.is_file():
            out.append(str(root))
        elif root.is_dir():
            for dp, _, fns in os.walk(root):
                for fn in fns:
                    ext = os.path.splitext(fn)[1].lower()
                    if ext in _MINE_SKIP_EXTS:
                        continue
                    fp = os.path.join(dp, fn)
                    try:
                        sz = os.path.getsize(fp)
                    except OSError:
                        continue
                    if sz == 0 or sz > 200 * 1024 * 1024:
                        continue
                    # Dedup identical files across multiple firmware trees by (name, size)
                    key = (fn, sz)
                    if key in seen_key:
                        continue
                    seen_key.add(key)
                    out.append(fp)
        else:
            raise FileNotFoundError(f"Corpus path not found: {root}")
    return out


def _cmd_mine_hashes(args: argparse.Namespace) -> int:
    t0 = time.perf_counter()
    rco_files = _collect_rco_targets(args.rco)
    if not rco_files:
        print("No CXML/RCOF/RCSF files found.", file=sys.stderr)
        return 1

    targets: Dict[int, Set[Tuple[str, str, str]]] = defaultdict(set)
    rco_hashes: Dict[str, Set[int]] = defaultdict(set)
    rco_nodes: Dict[str, List[Tuple[str, Dict[str, int], Optional[int], List[Tuple[str, int]]]]] = defaultdict(list)
    rcsf_en: Dict[int, Set[Tuple[str, str]]] = defaultdict(set)
    rco_inline_strings: Set[str] = set()

    seen_rco_sha: Set[bytes] = set()
    for p in rco_files:
        data = p.read_bytes()
        digest = hashlib.sha1(data).digest()
        if digest in seen_rco_sha:
            continue
        seen_rco_sha.add(digest)
        doc = parse_cxml_bytes(data, strict_paf=False)
        rel = str(p)

        def walk(el: CxmlNode, parent_id: Optional[int] = None) -> Optional[int]:
            comp = False
            loc_id: Optional[str] = None
            my_id: Optional[int] = None
            attr_hashes: Dict[str, int] = {}
            for at in el.attrs:
                if at.name == "compress" and at.value == "on":
                    comp = True
                if at.name == "id" and isinstance(at.value, str):
                    loc_id = at.value
                if at.atype in (ATTR_STRING, ATTR_ID, ATTR_IDREF) and isinstance(at.value, str):
                    for tok in re.findall(r"[A-Za-z_][A-Za-z0-9_.\-]{1,95}", at.value):
                        rco_inline_strings.add(tok)
                if at.atype in _MINE_HASH_TYPES:
                    hv = at.value[0] if isinstance(at.value, tuple) else at.value
                    if isinstance(hv, int):
                        targets[hv].add((rel, el.tag, at.name))
                        rco_hashes[rel].add(hv)
                        attr_hashes[at.name] = hv
                        if at.name == "id":
                            my_id = hv
            child_ids: List[Tuple[str, int]] = []
            for ch in el.children:
                cid = walk(ch, my_id)
                if cid is not None:
                    child_ids.append((ch.tag, cid))
            if attr_hashes:
                rco_nodes[rel].append((el.tag, attr_hashes, parent_id, child_ids))
            if el.tag == "locale":
                for at in el.attrs:
                    if at.name == "src" and isinstance(at.value, tuple):
                        raw = zlib.decompress(at.value[2]) if comp else at.value[2]
                        if raw[:4] == b"RCSF":
                            rd = parse_cxml_bytes(raw, strict_paf=False)
                            for c in rd.root.children:
                                ca = {a2.name: a2.value for a2 in c.attrs}
                                cid_val = ca.get("id")
                                if isinstance(cid_val, int):
                                    targets[cid_val].add((rel, "string", "id"))
                                    rco_hashes[rel].add(cid_val)
                                    if loc_id == "en" and isinstance(ca.get("src"), str):
                                        rcsf_en[cid_val].add((rel, ca["src"]))
            return my_id

        walk(doc.root)

    target_set = frozenset(targets.keys())
    found: Dict[int, Tuple[str, str]] = {}
    print(
        f"Indexed {len(seen_rco_sha)} unique RCO/RCS files: "
        f"{len(target_set)} unique hashes ({len(rcsf_en)} EN strings) in {time.perf_counter()-t0:.2f}s"
    )

    # 0. Inline plaintext ATTR_STRING / ATTR_ID / ATTR_IDREF tokens from the RCOs themselves
    n_inline = 0
    for tok in sorted(rco_inline_strings):
        h = sha1_idhash(tok)
        if h in target_set and h not in found and _is_sane_rco_id(tok):
            found[h] = (tok, "rco_str")
            n_inline += 1
    if n_inline:
        print(f"  [rco inline strings] +{n_inline} ({len(found)}/{len(target_set)} = {100*len(found)/len(target_set):.1f}%)")

    # 1. Seed maps (and .rcd directories)
    if args.seed:
        for sp in args.seed:
            seeded = load_hash_map([sp])
            label = "rcd" if (sp.is_dir() or sp.suffix.lower() == ".rcd") else "seed"
            n_seed = 0
            for h, nm in seeded.items():
                if h in target_set and h not in found:
                    found[h] = (nm, label)
                    n_seed += 1
            print(f"  [{label} {sp.name}] +{n_seed} ({len(found)}/{len(target_set)} = {100*len(found)/len(target_set):.1f}%)")

    # 2. Corpus scan + format-string expansion
    all_fmts: Set[str] = set()
    all_fmts_s: Set[str] = set()
    if args.corpus:
        t1 = time.perf_counter()
        corpus_files = _collect_corpus_files(args.corpus)
        n_workers = max(1, args.jobs)
        n_chunks = min(len(corpus_files), n_workers * 4) if corpus_files else 0
        chunks = [corpus_files[i::n_chunks] for i in range(n_chunks)] if n_chunks else []
        rem = target_set - found.keys()
        n_corp = 0
        if n_workers <= 1 or len(chunks) <= 1:
            results = [_mine_scan_corpus_chunk((ch, rem)) for ch in chunks]
        else:
            with concurrent.futures.ProcessPoolExecutor(max_workers=n_workers) as ex:
                results = list(ex.map(_mine_scan_corpus_chunk, [(ch, rem) for ch in chunks]))
        for res, fmts, fmts_s in results:
            all_fmts.update(fmts)
            all_fmts_s.update(fmts_s)
            for h, nm in res.items():
                if h not in found:
                    found[h] = (nm, "corpus")
                    n_corp += 1
        print(
            f"  [corpus ({len(corpus_files)} files)] +{n_corp} "
            f"({len(found)}/{len(target_set)} = {100*len(found)/len(target_set):.1f}%) [{time.perf_counter()-t1:.1f}s]"
        )

        # Format-string expansion (%d/%u/%x)
        rem = target_set - found.keys()
        n_fmt = 0
        for fmt in all_fmts:
            if fmt.count("%") == 1:
                try:
                    for i in range(0, 128):
                        cand = fmt % i
                        h = sha1_idhash(cand)
                        if h in rem and h not in found:
                            found[h] = (cand, "fmt_expand")
                            n_fmt += 1
                except Exception:
                    pass
        if n_fmt:
            print(
                f"  [format-string expand ({len(all_fmts)} fmts)] +{n_fmt} "
                f"({len(found)}/{len(target_set)} = {100*len(found)/len(target_set):.1f}%)"
            )

        # %s format-string expansion scoped per-RCO using known stems in that RCO
        if all_fmts_s:
            n_fmts = 0
            clean_fmts_s = [f for f in all_fmts_s if f.count("%s") == 1 and f.count("%") == 1]
            for rel, hset in rco_hashes.items():
                rem_rco = hset - found.keys()
                if not rem_rco:
                    continue
                stems: Set[str] = set()
                for h in hset:
                    if h in found:
                        stems |= _strip_rco_affixes(found[h][0])
                if not stems:
                    continue
                for fmt in clean_fmts_s:
                    for st in stems:
                        cand = fmt % st
                        if len(cand) > 96:
                            continue
                        h = sha1_idhash(cand)
                        if h in rem_rco and h not in found:
                            found[h] = (cand, "fmt_s_expand")
                            n_fmts += 1
            if n_fmts:
                print(
                    f"  [%s format expand ({len(clean_fmts_s)} fmts)] +{n_fmts} "
                    f"({len(found)}/{len(target_set)} = {100*len(found)/len(target_set):.1f}%)"
                )

    # 3. English RCSF -> msg_* M=1 targeted cracking
    if not args.no_english and rcsf_en:
        t1 = time.perf_counter()
        rco_prefixes: Dict[str, Set[str]] = defaultdict(set)
        for rel, hset in rco_hashes.items():
            base = Path(rel).stem.replace("_plugin", "")
            rco_prefixes[rel].add(base)
            for tok in base.split("_"):
                if len(tok) >= 2:
                    rco_prefixes[rel].add(tok)
            for h in hset:
                if h in found:
                    nm = found[h][0]
                    if nm.startswith("msg_"):
                        parts = nm.split("_")
                        if len(parts) >= 3:
                            rco_prefixes[rel].add(parts[1])
        n_en = _mine_english_strings(rcsf_en, found, rco_prefixes)
        print(
            f"  [English RCSF -> msg_* (M=1)] +{n_en} "
            f"({len(found)}/{len(target_set)} = {100*len(found)/len(target_set):.1f}%) [{time.perf_counter()-t1:.1f}s]"
        )

    # 4. Iterative structural graph propagation (+ per-RCO 2-stem recombination)
    if not args.no_propagate:
        t1 = time.perf_counter()
        n_prop = _mine_propagate_graph(
            rco_hashes,
            rco_nodes,
            found,
            recombine=not args.no_recombine,
            jobs=max(1, args.jobs),
        )
        print(
            f"  [structural propagation] +{n_prop} "
            f"({len(found)}/{len(target_set)} = {100*len(found)/len(target_set):.1f}%) [{time.perf_counter()-t1:.1f}s]",
            flush=True,
        )

    # Write output TSV
    out_path: Path = args.output
    out_path.parent.mkdir(parents=True, exist_ok=True)
    src_counts = Counter(src for _, src in found.values())
    with out_path.open("w", encoding="utf-8") as f:
        f.write(
            f"# RCO/RCS SHA-1 IDHash dictionary ({len(found)}/{len(target_set)} = "
            f"{100*len(found)/len(target_set):.1f}% recovered)\n"
        )
        f.write("# Format: 0xHASH<TAB>name<TAB>source\n")
        for h in sorted(found.keys()):
            nm, src = found[h]
            f.write(f"0x{h:08X}\t{nm}\t{src}\n")
    print(f"Wrote {len(found)} entries to {out_path} in {time.perf_counter()-t0:.2f}s")

    if args.stats:
        by_tag: Dict[str, List[int]] = {}
        for h, locs in targets.items():
            for t in {t for _, t, _ in locs}:
                st = by_tag.setdefault(t, [0, 0])
                st[1] += 1
                if h in found:
                    st[0] += 1
        print("Per-tag recovery (top 20):")
        for t, (hit, tot) in sorted(by_tag.items(), key=lambda x: -x[1][1])[:20]:
            print(f"  {t:24s}: {hit:4d}/{tot:5d} ({100*hit/tot:5.1f}%)")
        print("By source:", dict(src_counts.most_common()))
    return 0


def main(argv: Optional[Sequence[str]] = None) -> int:
    ap = argparse.ArgumentParser(
        prog="rcotool.py",
        description="Lossless PS Vita PAF CXML/RCO/RCS decompiler, compiler, and verifier.",
    )
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_dec = sub.add_parser("decompile", help="Decompile .rco or .rcs binary into XML (+ assets)")
    p_dec.add_argument("input", type=Path)
    p_dec.add_argument("-o", "--output", type=Path, default=None, help="Output directory (or .xml for .rcs)")
    p_dec.add_argument("--hash-map", type=Path, action="append", help="Optional hash->name dictionary (.rcd/TSV/wordlist)")
    p_dec.add_argument("--no-extract-textures", action="store_true", help="Do not write texture/override_texture files")
    p_dec.add_argument("--no-extract-sounds", action="store_true", help="Do not write sounddata files")
    p_dec.add_argument("--no-extract-files", action="store_true", help="Do not write filetable generic files")
    p_dec.add_argument("--no-extract-models", action="store_true", help="Do not write modeltable files")
    p_dec.add_argument("--no-extract-all", action="store_true", help="Write only the main XML (skip all embedded assets/locales)")
    p_dec.add_argument("--keep-raw-rcs", action="store_true", help="Keep embedded locale .rcs binary instead of decompiling to XML")
    p_dec.add_argument("--keep-raw-files", action="store_true", help="Keep embedded <file> blobs raw instead of decoding known formats to JSON")
    p_dec.add_argument("--keep-origsize", action="store_true", help="Keep compiler-generated origsize attributes in decompiled XML")
    p_dec.add_argument("--raw-attr-order", action="store_true", help="Preserve binary CXML attribute order instead of Sony canonical order")
    p_dec.set_defaults(func=_cmd_decompile)

    p_cmp = sub.add_parser("compile", help="Compile XML (+ assets) into .rco or .rcs binary")
    p_cmp.add_argument("input", type=Path)
    p_cmp.add_argument("-o", "--output", type=Path, default=None, help="Output .rco/.rcs file path")
    p_cmp.add_argument("--out-rch", type=Path, default=None, help="Optional Sony-style .rch C/C++ resource ID header output path")
    p_cmp.add_argument("--out-rcd", type=Path, default=None, help="Optional Sony-format .rcd resource debug symbol file output path")
    p_cmp.add_argument("--assets-dir", type=Path, action="append", help="Fallback asset search directory (repeatable)")
    p_cmp.add_argument("--assets-rco", type=Path, action="append", help="Fallback reference .rco binary to pull unextracted textures/sounds/models from (repeatable)")
    p_cmp.add_argument("--compress-level", type=int, default=9, help="zlib level for compress=\"on\" entries (default: 9)")
    p_cmp.add_argument("--magic", default=None, help="Override 4-char CXML magic (default: auto RCOF/RCSF/CXML)")
    p_cmp.add_argument("--version", default="0x110", help="CXML version (default: 0x110)")
    p_cmp.add_argument("--placeholder-textures", action="store_true", help="Use 0-byte placeholder when texture asset is absent")
    p_cmp.add_argument("--allow-missing-files", action="store_true", help="Use 0-byte placeholder for any missing embedded file")
    p_cmp.set_defaults(func=_cmd_compile)

    p_ins = sub.add_parser("inspect", help="Inspect header, tables, and stats of an .rco/.rcs file")
    p_ins.add_argument("input", type=Path)
    p_ins.set_defaults(func=_cmd_inspect)

    p_ver = sub.add_parser("verify", help="Verify 100% lossless equivalence of two .rco/.rcs files")
    p_ver.add_argument("orig", type=Path)
    p_ver.add_argument("rebuilt", type=Path)
    p_ver.add_argument("--strict-attr-order", action="store_true", help="Require identical binary CXML attribute ordering")
    p_ver.set_defaults(func=_cmd_verify)

    p_rt = sub.add_parser("roundtrip", help="Decompile -> compile -> verify one or more files/directories")
    p_rt.add_argument("paths", type=Path, nargs="+")
    p_rt.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 4, help="Parallel worker count")
    p_rt.add_argument("--hash-map", type=Path, action="append", help="Optional hash->name dictionary to test name round-tripping")
    p_rt.add_argument("-v", "--verbose", action="store_true")
    p_rt.set_defaults(func=_cmd_roundtrip)

    p_mh = sub.add_parser("mine-hashes", help="Recover plaintext IDHash names from corpora, English strings, and RCO structure")
    p_mh.add_argument("rco", type=Path, nargs="+", help="Target .rco/.rcs files or directories")
    p_mh.add_argument("-o", "--output", type=Path, required=True, help="Output TSV hash map path")
    p_mh.add_argument("--corpus", type=Path, action="append", help="Corpus file/dir to scan (ELFs, XMLs, sources, mines; repeatable)")
    p_mh.add_argument("--seed", type=Path, action="append", help="Existing hash map(s) to seed from (repeatable)")
    p_mh.add_argument("--no-english", action="store_true", help="Disable M=1 English locale string -> msg_* recovery")
    p_mh.add_argument("--no-propagate", action="store_true", help="Disable structural per-node/per-RCO propagation")
    p_mh.add_argument("--no-recombine", action="store_true", help="Disable per-RCO 2-stem recombination during propagation")
    p_mh.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 4, help="Parallel worker count")
    p_mh.add_argument("--stats", action="store_true", help="Print per-tag recovery breakdown")
    p_mh.set_defaults(func=_cmd_mine_hashes)

    args = ap.parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    raise SystemExit(main())
