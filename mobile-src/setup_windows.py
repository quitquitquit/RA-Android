"""Provision an isolated Windows x64 toolchain. Python 3.11.9 or later."""
from pathlib import Path
import hashlib, json, shutil, tarfile, urllib.request, zipfile
root=Path(__file__).resolve().parent
tools=root.parent/'toolchain'
tools.mkdir(exist_ok=True)
google='https://dl.google.com/android/repository/'
jobs=[
 ('android-ndk-r27c-windows.zip','27e49f11e0cee5800983d8af8f4acd5bf09987aa6f790d4439dda9f3643d2494','android-ndk-r27c/build/cmake/android.toolchain.cmake'),
 ('build-tools_r34-windows.zip','9be665ad74ef22bf0e489b37db465074484df79b95f26d759945d5c25a47b326','android-14/aapt2.exe'),
 ('cmake-3.22.1-windows.zip','c9a9d568452a20cf27d703cb21ef9529dd67bda6be048c4d4b884acb3ac3a2b8','cmake/bin/ninja.exe'),
 ('platform-34-ext7_r03.zip','16fdb74c55e59ae3ef52def135aec713508467bd56d7dabcd8c9be31fa8b20f3','android-34/android.jar'),
 ('jdk.zip','eafba0944f777abdc74d5aad16049c9b5a1275b6ce99e2939ba9f7f3e6f08c87','jdk-17.0.21.1+2/bin/javac.exe'),
 ('SDL2-2.30.9.tar.gz','24b574f71c87a763f50704bbb630cbe38298d544a1f890f099a4696b1d6beba4','SDL2-2.30.9/CMakeLists.txt')]
for name,digest,marker in jobs:
    if (tools/marker).is_file():continue
    path=tools/name
    if not path.exists():
        url=google+name
        if name=='jdk.zip':
            api='https://api.github.com/repos/adoptium/temurin17-binaries/releases/tags/jdk-17.0.21.1%2B2'
            with urllib.request.urlopen(api) as r:
                url=next(a['browser_download_url'] for a in json.load(r)['assets'] if a['name'].startswith('OpenJDK17U-jdk_x64_windows_hotspot_') and a['name'].endswith('.zip'))
        if name.endswith('.gz'):
            url='https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/'+name
        print('Downloading',name,flush=True)
        tmp=tools/(name+'.part')
        urllib.request.urlretrieve(url,tmp)
        tmp.replace(path)
    with path.open('rb') as f:
        if hashlib.file_digest(f,'sha256').hexdigest()!=digest:raise RuntimeError('Checksum mismatch '+str(path))
    if name.endswith('.gz'):
        with tarfile.open(path) as z:z.extractall(tools,filter='data')
    else:
        with zipfile.ZipFile(path) as z:z.extractall(tools/'cmake' if name.startswith('cmake') else tools)
    if not (tools/marker).is_file():raise RuntimeError(marker)
print('Toolchain ready')
