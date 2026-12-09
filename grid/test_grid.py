"""Laptop-side test of the PO16 protocol (stands in for the Computer).
usage: python3 grid/test_grid.py dump | chase | off | led N | loop LEN [ACTIVE...]"""
import mido, sys, time
cmd = sys.argv[1] if len(sys.argv) > 1 else "dump"
out, inp = mido.open_output('Grid'), mido.open_input('Grid')
cc = lambda n, v: out.send(mido.Message('control_change', channel=15, control=n, value=v))
if cmd == "dump":
    for _ in inp.iter_pending(): pass
    cc(127, 127); t = time.time(); got = {}
    while time.time() - t < 1.5:
        for m in inp.iter_pending():
            if m.type == 'control_change': got[(m.channel + 1, m.control)] = m.value
        time.sleep(0.01)
    for k in sorted(got): print(f"ch{k[0]} cc{k[1]} (pot {k[1]-32}) = {got[k]}")
    print(len(got), "values")
elif cmd == "chase":
    for v in range(16):
        cc(v, 127); time.sleep(0.4); cc(v, 0)
elif cmd == "led":
    for v in range(16): cc(v, 0)
    cc(int(sys.argv[2]), 127)
elif cmd == "loop":  # pots 0..LEN-1 and 8..8+LEN-1 in the loop (LEN 16 = all), listed pots active
    n = int(sys.argv[2]); act = {int(a) for a in sys.argv[3:]}
    for v in range(16):
        inloop = n >= 16 or (v % 8) < n
        cc(v, 127 if inloop and v in act else 1 if inloop else 0)
elif cmd == "off":
    for v in range(16): cc(v, 0)
