"""Check the two KiCad 10 boards together, including the mated J1 rows."""
import csv
from pathlib import Path
import re


def footprints(board):
    path = Path(__file__).parent / board / f"universal-{board}.kicad_pcb"
    with (path.parent / 'bom.csv').open(newline='') as stream:
        bom = {row['Reference']: row['Footprint'] for row in csv.DictReader(stream)}
    result = {}
    for block in path.read_text().split('\n\t(footprint "')[1:]:
        ref = re.search(r'\(property "Reference" "([^"]+)"', block)[1]
        origin = re.search(r'\(at ([^)]+)\)', block)[1]
        footprint = block.split('"', 1)[0]
        if not ref.startswith('H'):
            assert footprint == bom[ref], ref
        if re.fullmatch(r'[CRD]\d+', ref):
            assert footprint.endswith('_0805_2012Metric'), ref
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
    return result


def net(board, ref, pin):
    return board[ref][1][str(pin)][0]


def check_sensor(base):
    """Match the LTC1470 pinout and its active-high truth table to the harness."""
    assert 'JP1' not in base
    assert [net(base, 'J4', i) for i in (1, 2, 3)] == ['EN_3V', 'SENSOR_COM', 'EN_5V']
    assert [net(base, 'U9', i) for i in range(1, 9)] == [
        'CART', 'V5', 'EN_3V', 'EN_5V', 'GND', 'V33', 'V33', 'CART'
    ]
    for ref, ends in [('R16', ('V5', 'SENSOR_COM')), ('R17', ('GND', 'EN_3V')),
                      ('R18', ('GND', 'EN_5V')), ('R19', ('CART', 'GND'))]:
        assert {net(base, ref, i) for i in (1, 2)} == set(ends)

    # Dry contacts connect J4.2 to the indicated returns. The open inputs
    # are pulled low. Equal enables disconnect both power paths.
    for returns, expected in [((), None), ((1,), 'V33'), ((3,), 'V5'), ((1, 3), None)]:
        high = {net(base, 'J4', i) for i in returns}
        en1, en0 = (net(base, 'U9', pin) in high for pin in (3, 4))
        supply = None if en0 == en1 else net(base, 'U9', 2 if en0 else 6)
        assert supply == expected, returns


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
    assert net(base, 'U8', 14) == 'V33'
    assert [net(base, 'U3', k) for k in (1, 2, 3, 5, 6, 7, 8)] == [
        'V33', 'V33', 'GND', 'V5', 'GND', 'GND', 'V5'
    ]
    assert net(base, 'U3', 4).startswith('unconnected-')
    assert net(base, 'U8', 2) == 'CS2_N'
    for chip in ('U4', 'U5', 'U6', 'U7'):
        assert [net(base, chip, p) for p in (1, 22, 23, 24)] == ['V33', 'GND', 'CART', 'CART']
        assert net(base, chip, 2) == dict(U4='AD_OUT', U5='AD_OUT', U6='D_OUT', U7='V33')[chip]
    assert [net(base, 'U1', i) for i in (40, 41)] == ['AD_OUT', 'D_OUT']
    for ref, x, signal in [('SW1', 29, 'BOOT'), ('SW2', 73, 'RUN')]:
        assert base[ref][0] == f'{x - 3.25} 62.75'
        assert [net(base, ref, pin) for pin in (1, 2)] == [signal, 'GND']
    check_sensor(base)
    print('0805 footprints, front buttons, sensor wiring, J1 geometry, 40 contacts, cartridge pinout, translators and GPIO mapping passed.')


if __name__ == '__main__':
    check()
