"""Check the shared panel captions and syntax-check the embedded Founder page."""
from pathlib import Path
import json, re, subprocess, tempfile, argparse, sys
p=argparse.ArgumentParser();p.add_argument('--node',default='node');a=p.parse_args()
root=Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / 'tools'))
from embed_dashboard import read_dashboard

html = read_dashboard()
browser_html = subprocess.check_output(
    [a.node, '-e', "process.stdout.write(require('./tests/controller/dashboard_source.cjs').loadDashboard())"], cwd=root)
assert browser_html == html.encode('utf-8'), 'Browser fixtures differ from the firmware dashboard'

scripts=re.findall(r'<script>(.*?)</script>',html,re.S)
assert scripts, 'No embedded JavaScript found'
catalog = (root/'src/controller/panel_labels.h').read_text(encoding='utf-8')
labels = {}
for name, values in re.findall(r'^constexpr Caption (\w+)\{(.+)\};$', catalog, re.M):
    words = json.loads('[' + values + ']')
    assert name not in labels and len(words) in (2, 4), name
    for line, width in zip(words[:2] + words[-2:], (21, 21, 10, 10)):
        assert 0 < len(line) <= width and line.isascii() and line.isprintable(), (name, line)
    labels[name] = words[:2]
guide = json.loads(re.search(r'const panelCaptions=(\{.*?\});', html, re.S)[1])
assert {'Menu', 'Settings', 'Language', 'Cancel', 'Confirm'} <= guide.keys()
assert all(labels[key] == value for key, value in guide.items())
print(f'OLED widths and shared IDs passed for {len(labels)} labels and {len(guide)} guide entries')
wifi = (root/'src/modules/wifi_web.cpp').read_text(encoding='utf-8')
setup = re.search(r'const setupText=\{(.*?)\n\};', wifi, re.S)[1]
messages = {}
for key, raw in re.findall(r'^ (\w+):(\[.*\]),$', setup, re.M):
    pair = json.loads(raw)
    assert key not in messages and len(pair) == 2, key
    assert all(isinstance(s, str) and (s or key == 'empty') for s in pair), key
    assert sorted(re.findall(r'\{\d+\}', pair[0])) == sorted(re.findall(r'\{\d+\}', pair[1])), key
    messages[key] = pair
errors = set(re.findall(r'"error":"([A-Z_]+)"', wifi))
assert errors and errors <= messages.keys(), errors - messages.keys()
keys = set(re.findall(r"(?:say\('\w+',|tr\()'(\w+)'", wifi))
assert keys and keys <= messages.keys(), keys - messages.keys()
setup_scripts = re.findall(r'<script>(.*?)</script>', wifi, re.S)
assert len(setup_scripts) == 1
scripts += setup_scripts
print(f'Wi-Fi setup translations passed for {len(messages)} messages including {len(errors)} HTTP errors')
with tempfile.TemporaryDirectory(prefix='grova-founder-web-') as temp:
    for i,script in enumerate(scripts):
        path=Path(temp)/f'page-{i}.js';path.write_text(script,encoding='utf-8')
        subprocess.run([a.node,'--check',str(path)],check=True)
print('Founder web JavaScript syntax passed')
