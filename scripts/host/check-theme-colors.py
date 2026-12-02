#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Reject new literal UI hex colors outside the shared theme.

Diagnostic pixel fixtures, material/channel data, and branding vector assets are
not interface colors. QColor/fromRgb calls with computed data remain valid.
"""
from pathlib import Path
import re
root = Path(__file__).resolve().parents[2]
failures = []
sources = [*(root / 'native/host').rglob('*'), *(root / 'native/harness').rglob('*')]
# .inc files are source fragments split out of .cc files (main.cc's Viewport, for one).
for path in sources:
    if path.suffix not in ('.cc', '.hh', '.inc') or path.name == 'Theme.hh':
        continue
    if 'Demo' in path.name or 'Test' in path.name:
        continue
    for number, line in enumerate(path.read_text().splitlines(), 1):
        if re.search(r'Qt::(?:gray|darkGray|lightGray)\b|#[0-9a-fA-F]{3,8}\b|\brgba?\(\s*\d+\s*,|(?:color|background)\s*:\s*(?:white|black|gr[ae]y)\b', line):
            failures.append(f'{path.relative_to(root)}:{number}: {line[:160]}')
if failures:
    raise SystemExit('\n'.join(failures))
print('UI color audit passed: all literal hex/QSS RGB colors use Theme.hh tokens.')

# Validate the actual product tokens, including the requested brand accent.
source = (root / 'native/host/ui/theme/Theme.hh').read_text()
colors = dict(re.findall(r'inline constexpr auto (\w+) = "(#[0-9A-Fa-f]{6})";', source))
for name, alias in re.findall(r'inline constexpr auto (\w+) = (\w+);', source):
    colors[name] = colors[alias]
# Theme.hh also carries non-color QSS tokens, such as the shared control radius.
metrics = dict(re.findall(r'inline constexpr auto (\w+) = "([^"#][^"]*)";', source))
for path in sources:
    if path.suffix not in ('.cc', '.hh', '.inc'):
        continue
    for token in re.findall(r'@([A-Za-z]+)@', path.read_text()):
        if token not in colors and token not in metrics:
            raise SystemExit(f'{path.name}: unknown QSS token {token}')
# Exact source colors take precedence over the previous theme's contrast targets.
import xml.etree.ElementTree as ET
xml = ET.parse(root / 'assets/theme/Turquoise_Dark.xml')
ui = xml.find('.//ThemeUserInterface')
# Since 2026-12-01 the neutral surfaces, lines and text follow clean-design's
# dark theme (standards/design/clean-design/assets/tokens.json); Turquoise Dark
# still supplies the accent, the axes and the viewport, which is content.
source_roles = {
    'Viewport': (xml.find('.//ThemeGradientColors'), 'high_gradient'),
    'ViewportEdge': (xml.find('.//ThemeGradientColors'), 'gradient'),
    'Accent': (ui.find('./wcol_tool/ThemeWidgetColors'), 'inner_sel'),
    'AxisX': (ui, 'axis_x'), 'AxisY': (ui, 'axis_y'), 'AxisZ': (ui, 'axis_z'),
}
clean_dark = {
    'Recessed': '#1B1D1F', 'Canvas': '#1F2124', 'Surface': '#26282C', 'Paper': '#2A2D31',
    'Input': '#303338', 'Border': '#3A3D42', 'LineStrong': '#4A4E54', 'Text': '#F3F4F6',
    'Muted': '#AEB2B9', 'Tertiary': '#979CA3', 'Placeholder': '#6E737B',
}
for token, value in clean_dark.items():
    assert colors[token].lower() == value.lower(), token
for token, (node, attribute) in source_roles.items():
    assert colors[token].lower() == node.get(attribute)[:7].lower(), token
print(f'Theme source mapping passed: {len(source_roles)} Turquoise Dark and {len(clean_dark)} clean-design colors.')
