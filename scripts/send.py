"""Sends an update from a release (now-playing-cosmic-unicorn.bin.gz) to a panel over the local network, as it is:

    .tools/esphome/venv/bin/python scripts/send.py <panel address> now-playing-cosmic-unicorn.bin.gz

ESPHome's own tool compresses whatever file it is given. An update is compressed already and may end with its signature,
so it would be compressed once more, and the panel would find no signature at the end of what it stored. Here the tool is
told to leave the file alone. Copied from the sister project Tidepool.

A panel built with a key takes only a file signed with it; a panel built without one refuses a signed file and takes an
unsigned one (docs/UPDATES.md).
"""
import sys

from esphome import espota2
from esphome.__main__ import main

if len(sys.argv) != 3:
    sys.exit(__doc__)
espota2.gzip.compress = lambda data, compresslevel=9: data
sys.argv = ["esphome", "upload", "--device", sys.argv[1], "--ota-port", "2040", "--file", sys.argv[2]]
sys.exit(main())
