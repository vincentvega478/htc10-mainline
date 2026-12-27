#!/usr/bin/env python3
"""Writes htccam-regs.h: the register lists out of HTC's libmmcamera_*.so (Android system copy).
Use: make-regs.py FOLDER-WITH-LIBRARIES > htccam-regs.h"""
import struct, sys
def lists(name, chip, modes, full10=False):
    d = open(f'{sys.argv[1]}/libmmcamera_{name}.so', 'rb').read()[0x3000:]     # .data
    def lst(o):
        r = []
        while struct.unpack_from('<I', d, o)[0]:
            r.append(struct.unpack_from('<HHI', d, o)); o += 8
        return r
    todo = [('start', lst(0x46c)), ('stop', lst(0x79c))] + [(m, lst(0x3bee4 + 0x4010 * i)) for i, m in modes]
    if full10:      # not in HTC's list: the 10-bit reading of the wide mode with the whole height of the 12-bit one
        whole = {0x30d5: 0, 0x30d6: 0, 0x30d7: 0, 0x30d8: 0, 0x312f: 0xf6, 0x3130: 0x0b, 0x3131: 0xe6, 0x3132: 0x0b}
        todo.append(('4104x3046_10', [(a, whole.get(a, v), t) for a, v, t in dict(todo)['4104x2298_10']]))
    # black level 64 instead of HTC's 50: Nura's camera software only knows steps of 4 and would leave shadows reddish
    todo = [(n, [(x, 0x40 if chip == 'imx377' and x == 0x3045 else v, t) for x, v, t in r]) for n, r in todo]
    for n, r in todo:
        print(f'static const struct cam_reg {chip}_{n}[] = {{')
        for i in range(0, len(r), 6):
            print('\t' + ' '.join('{0x%04x, 0x%02x%s},' % (a, v, ', %d' % t if t else '') for a, v, t in r[i:i+6]))
        print('};\n')
print('/* Made by make-regs.py from the camera files of HTC\'s Android; address, value, wait in microseconds. */\n')
lists('imx377_htc', 'imx377', [(0, '4104x3046_12'), (2, '2052x1520_10'), (3, '4104x2298_10')], full10=True)
lists('s5k4e6_htc', 's5k4e6', [(0, '2592x1944_10')])
