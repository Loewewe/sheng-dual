#!/usr/bin/env python3
"""Stage the WN8030 cover keyboard type for the macOS Data addon.

loginwindow reads /Library/Preferences/com.apple.keyboardtype.plist to identify
built-in HID keyboards.  Without <ProductID>-<VendorID>-<CountryCode> = 40 (ANSI)
for the Xiaomi cover (0x00a3-0x15d9-0), it opens Keyboard Setup Assistant.
The daemon only adds a missing key through cfprefsd, preserving any user choice
and every other key already in the file.
"""
import argparse
import json
import plistlib
from pathlib import Path

KEY = "163-5593-0"
TYPE = 40

DAEMON = r'''#!/bin/sh
set -u
DOMAIN=/Library/Preferences/com.apple.keyboardtype
KEY=163-5593-0
TYPE=40
has() {
    /usr/bin/defaults read "$DOMAIN" keyboardtype 2>/dev/null |
        /usr/bin/grep -Eq "^[[:space:]]*\"?$KEY\"?[[:space:]]*="
}
has && exit 0
n=0
while [ "$n" -lt 15 ]; do
    if /usr/bin/defaults write "$DOMAIN" keyboardtype -dict-add "$KEY" -int "$TYPE" 2>/dev/null && has; then
        break
    fi
    n=$((n + 1))
    /bin/sleep 1
done
if ! has; then
    /usr/bin/logger -t sheng-keyboard-type "could not add $KEY (keyboardtype is not a dictionary?)"
    exit 1
fi
n=0
until /usr/bin/plutil -extract "keyboardtype.$KEY" raw -o - "$DOMAIN.plist" >/dev/null 2>&1; do
    n=$((n + 1))
    if [ "$n" -ge 10 ]; then
        /usr/bin/logger -t sheng-keyboard-type "$KEY reads back but is not stored"
        exit 1
    fi
    /bin/sleep 1
done
/usr/bin/logger -t sheng-keyboard-type "added $KEY as type $TYPE (ANSI)"
exit 0
'''

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('output', type=Path, help='runtime addon tool output directory')
args = parser.parse_args()
out = args.output.resolve()
(out / 'bin').mkdir(parents=True, exist_ok=True)
(out / 'daemons').mkdir(parents=True, exist_ok=True)
script = out / 'bin/sheng-keyboard-type'
script.write_text(DAEMON)
script.chmod(0o755)
job = {
    'Label': 'org.unixnu.sheng.keyboard-type',
    'ProgramArguments': ['/bin/sh', '/private/var/ngpu/bin/sheng-keyboard-type'],
    'RunAtLoad': True,
    'LaunchOnlyOnce': True,
    'UserName': 'root',
    'ProcessType': 'Background',
    'ThrottleInterval': 30,
}
(out / 'daemons/org.unixnu.sheng.keyboard-type.plist').write_bytes(plistlib.dumps(job))
(out / 'report.json').write_text(json.dumps({
    'directories': {
        'bin': 'bin',
        'Library/LaunchDaemons': 'daemons',
    },
}, indent=2) + '\n')
print('Staged sheng keyboard type daemon: ' + str(out / 'daemons/org.unixnu.sheng.keyboard-type.plist'))
