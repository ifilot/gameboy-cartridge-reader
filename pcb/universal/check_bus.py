"""Check the two KiCad 10 boards together, including the mated J1 rows."""
import csv
from pathlib import Path
import re


BASE_0402 = {'C1', 'R1', 'R2', 'R3', 'R4', 'R8', *(f'C{i}' for i in range(4, 17))}


def footprints(board):
    path = Path(__file__).parent / board / f"universal-{board}.kicad_pcb"
    with (path.parent / 'bom.csv').open(newline='') as stream:
        bom = {row['Reference']: row['Footprint'] for row in csv.DictReader(stream)}
    result = {}
    layout = path.read_text()
    layers = layout.split('\n\t(layers', 1)[1].split('\n\t)', 1)[0]
    assert re.findall(r'"(\w+\.Cu)"', layers) == ['F.Cu', 'B.Cu'], board
    for block in layout.split('\n\t(footprint "')[1:]:
        ref = re.search(r'\(property "Reference" "([^"]+)"', block)[1]
        origin = re.search(r'\(at ([^)]+)\)', block)[1]
        footprint = block.split('"', 1)[0]
        if not ref.startswith('H'):
            assert footprint == bom[ref], ref
        if re.fullmatch(r'[CRD]\d+', ref):
            small = board == 'base' and ref in BASE_0402
            assert footprint.endswith('_0402_1005Metric' if small else '_0805_2012Metric'), ref
        if ref in ('SW1', 'SW2'):
            assert footprint == 'Button_Switch_THT:SW_PUSH_6mm_H5mm'
            assert block.count('(drill 1.1)') == 4
        if ref.startswith('H'):
            assert 'MountingHole_3.2mm_M3"' in block and '(drill 3.2)' in block
        if ref.startswith('U') and ref != 'U1':
            assert block.startswith("Package_SO:SOIC-"), ref
        pins = {}
        for pad in block.split('\n\t\t(pad "')[1:]:
            pad = pad.split('\n\t\t)', 1)[0]
            net = re.search(r'\(net "([^"]+)"', pad)
            if net:
                pins[pad.split('"')[0]] = (net[1], re.search(r'\(at ([^)]+)\)', pad)[1])
        result[ref] = (origin, pins)
    if board == 'base':
        # Keep the entire via land outside the RP2040's 7 mm square body.
        cx, cy = map(float, result['U1'][0].split()[:2])
        for via in layout.split('\n\t(via\n')[1:]:
            x, y = map(float, re.search(r'\(at ([^)]+)\)', via)[1].split())
            radius = float(re.search(r'\(size ([^)]+)\)', via)[1]) / 2
            dx = max(0, abs(x - cx) - 3.5)
            dy = max(0, abs(y - cy) - 3.5)
            assert dx**2 + dy**2 >= radius**2, ('via under U1', x, y)
    return result


def net(board, ref, pin):
    return board[ref][1][str(pin)][0]


def check_power(base):
    """Match the decoder, latch and supply pins to their data sheets."""
    assert 'J4' not in base and 'JP1' not in base
    for ref, pins in {
        'U10': 'GND MODE0 MODE1 - AD_OUT D_OUT LOAD_N GND - - - LOAD LOAD_N GND GND +3V3',
        'U11': 'RUN M_AD0 LOAD +3V3 EN_3V - GND - EN_5V +3V3 LOAD M_AD1 RUN +3V3',
        'U9': 'CART +5V EN_3V EN_5V GND +3V3 +3V3 CART',
    }.items():
        for pin, expected in enumerate(pins.split(), 1):
            actual = net(base, ref, pin)
            if expected == '-':
                assert actual.startswith('unconnected-'), (ref, pin)
            else:
                assert actual == expected, (ref, pin, actual)
    for ref, ends in {
        'R12': 'MODE0 GND', 'R13': 'MODE1 GND', 'R16': '+3V3 RUN',
        'R17': 'GND EN_3V', 'R18': 'GND EN_5V', 'R19': 'CART GND',
        'C29': '+3V3 GND', 'C30': '+3V3 GND', 'C31': 'RUN GND',
    }.items():
        assert {net(base, ref, i) for i in (1, 2)} == set(ends.split()), ref
    for pin, pad in [(2, 2), (12, 3)]:
        assert net(base, 'U11', pin) == net(base, 'U1', pad)


def check():
    base, slot = map(footprints, ('base', 'slot'))
    for board in (base, slot):
        assert {k for k in board if k.startswith('H')} == {'H1', 'H2', 'H3', 'H4'}
    # Front is away from USB. The slot on the upright faces the operator.
    assert base['J1'][0] == '26.87 37.785 90'
    assert base['J2'][0] == '52 3.675 180'
    assert slot['J2'][0] == '40 12 180'
    # Rotated by 180 degrees, cartridge VCC is left of GND, label toward front.
    assert slot['J2'][1]['1'][1].split()[0] == '23.25'
    assert slot['J2'][1]['32'][1].split()[0] == '-23.25'
    x, y, _ = map(float, base['J1'][0].split())
    assert abs(x + 19 * 2.54 / 2 - 51) < 1e-6
    assert abs(y - 3.81 + (0.8 + 3.25) / 2 - 36) < 1e-6
    assert slot['J1'][0] == '15.87 24.7 90'
    for i in range(40):
        # The long socket tails (odd pins) mate with the front header row.
        for pcb, sign in ((base, 1), (slot, -1)):
            _, at = pcb['J1'][1][str(i + 1)]
            assert list(map(float, at.split())) == [sign * 2.54 * (i % 2), round(2.54 * (i // 2), 2), 90]
        assert net(base, 'J1', i+1) == net(slot, 'J1', i+1), i+1
    signals = [f'AD{i}' for i in range(16)] + [f'D{i}' for i in range(8)]
    controls = ['WR_N', 'RD_N', 'CS_N', 'CS2_N']
    expected = signals + controls + ['CART'] * 2 + ['GND'] * 10
    assert sorted(net(base, 'J1', i) for i in range(1, 41)) == sorted(expected)
    cartridge = ['CART', 'GND', *controls[:3], *signals, 'CS2_N', None, 'GND']
    for i, name in enumerate(cartridge, 1):
        actual = net(slot, 'J2', i)
        assert actual == name if name else actual.startswith('unconnected-'), i
    gpio_pads = [*range(2, 10), *range(11, 19), *range(27, 33), *range(34, 42)]
    for i, signal in enumerate(signals + controls[:3]):
        chip = f'U{4 + i // 8}'
        a = (10 - i % 8) if i < 24 else (5 - i % 8)
        assert net(base, chip, a) == net(base, 'U1', gpio_pads[i]), i
        assert net(base, chip, 24 - a) == signal, i
    assert net(base, 'U1', 39) == net(base, 'U8', 1)
    assert [net(base, 'U8', k) for k in (3, 5, 7, 9, 11, 13)] == ['GND'] * 6
    assert net(base, 'U8', 14) == '+3V3'
    assert [net(base, 'U3', k) for k in (1, 2, 3, 5, 6, 7, 8)] == [
        '+3V3', '+3V3', 'GND', '+5V', 'GND', 'GND', '+5V'
    ]
    assert net(base, 'U3', 4).startswith('unconnected-')
    assert net(base, 'U8', 2) == 'CS2_N'
    for chip in ('U4', 'U5', 'U6', 'U7'):
        assert [net(base, chip, p) for p in (1, 22, 23, 24)] == ['+3V3', 'GND', 'CART', 'CART']
        assert net(base, chip, 2) == dict(U4='AD_OUT', U5='AD_OUT', U6='D_OUT', U7='+3V3')[chip]
    assert [net(base, 'U1', i) for i in (40, 41)] == ['MODE0', 'MODE1']
    for ref, x, signal in [('SW1', 29, 'BOOT'), ('SW2', 73, 'RUN')]:
        assert base[ref][0] == f'{x - 3.25} 62.75'
        assert [net(base, ref, pin) for pin in (1, 2)] == [signal, 'GND']
    check_power(base)
    print('Passive footprints, U1 via clearance, front buttons, power control, J1 geometry, 40 contacts, cartridge pinout, translators and GPIO mapping passed.')


if __name__ == '__main__':
    check()
