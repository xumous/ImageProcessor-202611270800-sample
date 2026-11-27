import json, os, shutil, urllib.request
from PIL import Image

BASE = 'http://127.0.0.1:18119'
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
SAMPLE = os.path.join(ROOT, 'versions', 'v03_c_win32', 'sample.jpg')
OUT = os.path.join(ROOT, 'versions', 'v19_cangjie', 'build', 'verify')
os.makedirs(OUT, exist_ok=True)


def post(path, obj):
    req = urllib.request.Request(BASE + path, data=json.dumps(obj).encode(),
                                 headers={'Content-Type': 'application/json'})
    return json.loads(urllib.request.urlopen(req, timeout=300).read().decode())


def get(path):
    return urllib.request.urlopen(BASE + path, timeout=300).read()


print('open', post('/api/open', {'path': SAMPLE})['ok'])
st = json.loads(get('/api/state').decode())
p = st['params']

# 水印（文字 + 图片）
p['wmEnabled'] = True
p['wmText'] = 'XuVision 徐某'
p['wmSize'] = 6.0
p['wmPosition'] = 0
p['wmImagePath'] = SAMPLE
p['wmImageScale'] = 12.0
p['wmPosition'] = 8
r = post('/api/render', p)
print('render watermark', r['ok'], r['elapsed'])
print('export png',
      post('/api/export', {'params': p, 'format': 'png', 'quality': 95, 'path': os.path.join(OUT, 'wm.png')}))

# 几何 + 特效 + CV
p2 = dict(p)
p2['quarterTurns'] = 1
p2['flipH'] = True
p2['effectType'] = 11
p2['duotoneShadow'] = 0xFF102040
p2['duotoneHighlight'] = 0xFFF0D080
r2 = post('/api/render', p2)
print('render geometry+effect', r2['ok'], r2['elapsed'])
print('export bmp',
      post('/api/export', {'params': p2, 'format': 'bmp', 'quality': 95, 'path': os.path.join(OUT, 'geo.bmp')}))

# 16 位 TIFF
p3 = st['params']
print('export tif16', post('/api/export', {'params': p3, 'format': 'tif', 'quality': 95, 'sixteen': True,
                                           'path': os.path.join(OUT, 'out16.tif')}))
print('export ico',
      post('/api/export', {'params': p3, 'format': 'ico', 'quality': 95, 'path': os.path.join(OUT, 'out.ico')}))

# LUT
print('lut', post('/api/lut', {'params': p3, 'path': os.path.join(OUT, 'look.cube')}))

# 预设
print('preset save', post('/api/preset', {'op': 'save', 'name': '自检预设', 'params': p2})['ok'])
print('preset list', [x['name'] for x in post('/api/preset-list', {})['presets']][:12])
print('preset export',
      post('/api/preset', {'op': 'export', 'name': '自检预设', 'params': p2, 'path': os.path.join(OUT, 'preset.json')})[
          'ok'])
print('preset import', post('/api/preset', {'op': 'import', 'path': os.path.join(OUT, 'preset.json')})['ok'])

# 灰世界 / 吸管 / 人脸
print('grayworld', post('/api/grayworld', {})['ok'])
print('wb', post('/api/wb', {'x': 0.5, 'y': 0.5})['ok'])
print('face', post('/api/face', {})['ok'])

# 批处理：造两张测试图
bdir = os.path.join(OUT, 'batch_src');
os.makedirs(bdir, exist_ok=True)
shutil.copyfile(SAMPLE, os.path.join(bdir, 'a.jpg'))
shutil.copyfile(SAMPLE, os.path.join(bdir, 'b.jpg'))
bd = os.path.join(OUT, 'batch_out');
os.makedirs(bd, exist_ok=True)
res = post('/api/batch', {'params': p3, 'files': bdir, 'outDir': bd, 'format': 'jpg', 'quality': 90, 'sixteen': False,
                          'preset': '自检预设'})
print('batch logs', res['logs'])

# 校验结果
for name in ['wm.png', 'geo.bmp', 'out16.tif', 'out.ico']:
    path = os.path.join(OUT, name)
    im = Image.open(path)
    print(name, im.size, im.mode, os.path.getsize(path))
import tifffile

a = tifffile.imread(os.path.join(OUT, 'out16.tif'))
print('tif16 dtype', a.dtype, a.shape)
print('cube lines', len(open(os.path.join(OUT, 'look.cube')).read().splitlines()))
print('batch files', os.listdir(bd))
