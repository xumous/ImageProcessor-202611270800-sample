import json, urllib.request

BASE = 'http://127.0.0.1:18119'


def post(path, obj):
    req = urllib.request.Request(BASE + path, data=json.dumps(obj).encode(),
                                 headers={'Content-Type': 'application/json'})
    return json.loads(urllib.request.urlopen(req, timeout=180).read().decode())


st = json.loads(urllib.request.urlopen(BASE + '/api/state').read().decode())
p = st['params']
p['contrast'] = 25
p['filmStock'] = 'kodak_portra_400'
p['filmStrength'] = 0.7
p['grainEnabled'] = True
p['vignetteEnabled'] = True
p['vignetteAmount'] = 20
r = post('/api/render', p)
print('render', r['ok'], r['elapsed'], r['hist']['max'])
ex = post('/api/export',
          {'params': p, 'format': 'jpg', 'quality': 92, 'path': 'versions\\v19_cangjie\\build\\api_export.jpg',
           'lutPath': 'versions\\v19_cangjie\\build\\api_export.cube'})
print('export', ex)
pr = post('/api/preset', {'op': 'save', 'name': '测试预设', 'params': p})
print('preset save', pr['ok'], len(pr['presets']))
ap = post('/api/preset', {'op': 'apply', 'name': '测试预设'})
print('apply', ap['ok'], ap['params']['contrast'])
