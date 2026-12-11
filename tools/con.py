#!/usr/bin/env python3
"""Send console commands and print the replies (scripted runs over ssh).

  python3 tools/con.py /dev/ttyACM0 "tvp status" "fld set mac_en 1"
"""
import os, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from cap2png import Port

p = Port(sys.argv[1])
p.command("")
for c in sys.argv[2:]:
    print(p.command(c, 10.0).replace("\r", "").rstrip())
