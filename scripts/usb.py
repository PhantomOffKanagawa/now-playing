# The settings of a panel through its cable (docs/USB.md):
#   python scripts/usb.py [--port /dev/ttyACM0] [--json] hello | list | get <id> | set <id> <value> | press <id> | portal | log [seconds]
# list prints every thing with its value, get one, set changes one, press presses a button, log prints the panel's log without the lines of this
# protocol. --json prints the panel's answers as they came, one object a line. --program "<command>" talks to a program's input and output in
# place of a port, which is how a test uses it. Needs pyserial for a port (.tools/esphome/venv/bin/python has it).
import json, random, re, shlex, subprocess, sys, threading, time, queue

args = sys.argv[1:]
def word(name):
    if name in args:
        i = args.index(name); value = args[i + 1]; del args[i:i + 2]; return value
    return ''
port_name, program, as_json = word('--port'), word('--program'), '--json' in args
if as_json: args.remove('--json')
if not args or args[0] not in ('hello', 'list', 'get', 'set', 'press', 'portal', 'log'): sys.exit(__doc__ or 'usb.py hello | list | get <id> | set <id> <value> | press <id> | portal | log [seconds]')

lines = queue.Queue()
if program:
    child = subprocess.Popen(shlex.split(program), stdin=subprocess.PIPE, stdout=subprocess.PIPE)
    send = lambda data: (child.stdin.write(data), child.stdin.flush())
    def pump():
        for line in child.stdout: lines.put(line)
else:
    import serial
    link = serial.Serial(port_name or '/dev/ttyACM0', 115200, timeout=0.2)
    send = lambda data: (link.write(data), link.flush())
    def pump():
        rest = b''
        while True:
            try: rest += link.read(4096)
            except Exception: lines.put(None); return
            while b'\n' in rest: line, rest = rest.split(b'\n', 1); lines.put(line + b'\n')
threading.Thread(target=pump, daemon=True).start()

def answers(command, wait=5.0):
    """Sends one line and gives the objects of its answer, the last of which has ok. A line of the log that comes between is left out."""
    seq = random.randrange(65536); send(b'\n' + ('NP1 %d %s\n' % (seq, command)).encode()); got, end = [], time.time() + wait
    while time.time() < end:
        try: line = lines.get(timeout=max(0.01, end - time.time()))
        except queue.Empty: break
        if line is None: sys.exit('The port went away.')
        if not line.startswith(b'NP1 {'): continue
        try: thing = json.loads(line[4:].decode('utf8'))
        except ValueError: continue
        if thing.get('seq') != seq and not (thing.get('seq') is None and thing.get('ok') is False): continue
        got.append(thing)
        if 'ok' in thing: return got
    sys.exit('No answer from the panel within %g seconds.' % wait)

def show(value): return 'on' if value is True else 'off' if value is False else '-' if value is None else str(value)
def table(things):
    options = {}
    for t in things:
        if 'from' in t: options.setdefault(t['id'], []).extend(t['options'])
    for t in things:
        if 'kind' not in t: continue
        more = ''
        if t['kind'] == 'number': more = '%s to %s by %s %s' % (show(t['min']), show(t['max']), show(t['step']), t.get('unit', ''))
        elif t['kind'] == 'sensor': more = t.get('unit', '')
        elif t['kind'] == 'select': more = ' | '.join(options.get(t['id'], []))
        elif t['kind'] == 'light': more = 'brightness %s' % t.get('brightness')
        elif t['kind'] == 'text': more = 'up to %s bytes' % t.get('max')
        print('%-28s %-11s %-10s %-28s %s' % (t['id'], t['kind'], t.get('group', ''), show(t.get('value')) if t['kind'] != 'button' else '', more.strip()))

what = args[0]
if what == 'log':
    end = time.time() + float(args[1]) if len(args) > 1 else None
    while end is None or time.time() < end:
        try: line = lines.get(timeout=0.2)
        except queue.Empty: continue
        if line is None: sys.exit('The port went away.')
        if line.startswith(b'NP1 ') or b'IMPROV' in line: continue
        print(re.sub(r'\x1b\[[0-9;]*m', '', line.decode('utf8', 'replace')).rstrip())
    sys.exit(0)
command = what if what in ('hello', 'list', 'portal') else what + ' ' + ' '.join(args[1:2]) + (' ' + ' '.join(args[2:]) if what == 'set' else '')
if what in ('get', 'set', 'press') and len(args) < 2: sys.exit('Which one? usb.py list names them.')
got = answers(command)
if as_json: print('\n'.join(json.dumps(t, ensure_ascii=False) for t in got))
elif not got[-1]['ok']: print('The panel says: ' + got[-1]['error'])
elif what == 'hello': print('%s %s on %s, %d things' % (got[-1]['name'], got[-1]['version'], got[-1]['board'], got[-1]['count']))
elif what in ('list', 'get'): table(got)
elif what == 'portal': print('\n'.join('%6d s  %s%s' % (t['at'], t['note'], '  (%d times)' % t['times'] if t['times'] > 1 else '') for t in got[:-1]) or 'Nothing has happened on the panel\'s own network since it started.')
elif what == 'set': print('%s is now %s' % (got[-1]['id'], show(got[-1]['value'])))
else: print('pressed ' + got[-1]['id'])
sys.exit(0 if got[-1]['ok'] else 1)
