import os, sys, zipfile

base_apk, new_dex, arm64_dir, out_apk = sys.argv[1:5]
skip_lib_prefix = 'lib/armeabi-v7a/'
with zipfile.ZipFile(base_apk, 'r') as zin, zipfile.ZipFile(out_apk, 'w', allowZip64=True) as zout:
    for item in zin.infolist():
        name = item.filename
        if name == 'classes.dex':
            continue
        if name.startswith(skip_lib_prefix):
            continue
        if name.startswith('META-INF/') and name.upper().endswith(('.SF', '.RSA', '.DSA', '.EC', 'MANIFEST.MF')):
            continue
        data = zin.read(name)
        zi = zipfile.ZipInfo(name, date_time=item.date_time)
        zi.compress_type = item.compress_type
        zi.external_attr = item.external_attr
        zi.internal_attr = item.internal_attr
        zi.create_system = item.create_system
        zout.writestr(zi, data)
    # Uncompressed new classes.dex is fine; zipalign will align it.
    zi = zipfile.ZipInfo('classes.dex', date_time=(2027, 1, 1, 10, 39, 20))
    zi.compress_type = zipfile.ZIP_DEFLATED
    zout.writestr(zi, open(new_dex, 'rb').read())
    for fname in sorted(os.listdir(arm64_dir)):
        if not fname.endswith('.so'):
            continue
        src = os.path.join(arm64_dir, fname)
        zi = zipfile.ZipInfo('lib/arm64-v8a/' + fname, date_time=(2027, 1, 1, 10, 39, 20))
        zi.compress_type = zipfile.ZIP_DEFLATED
        zout.writestr(zi, open(src, 'rb').read())
print('wrote', out_apk, os.path.getsize(out_apk))
