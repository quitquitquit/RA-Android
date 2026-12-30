from pathlib import Path
import zipfile,hashlib,subprocess,sys,tempfile
root=Path(__file__).resolve().parent
t=root.parent/'toolchain'
sdk=t/'android-14'
apk=root/'out/mobile-0.9.1-test.apk'
java=next(t.glob('jdk-17*/bin/java.exe'))
llvm=t/'android-ndk-r27c/toolchains/llvm/prebuilt/windows-x86_64/bin'
def run(*argv):
 return subprocess.check_output(list(map(str,argv)),stderr=subprocess.STDOUT)
def require(ok,name):
 if not ok:raise RuntimeError(name)
 print('PASS',name)
print('SHA256',hashlib.sha256(apk.read_bytes()).hexdigest())
run(sdk/'zipalign.exe','-c','4',apk)
print(run(java,'-jar',sdk/'lib/apksigner.jar','verify','--verbose',apk).decode(errors='replace'))
badging=run(sdk/'aapt2.exe','dump','badging',apk)
for field in [b"org.ra2.engine",b"versionCode='901000'",b"versionName='0.9.1'",b"arm64-v8a",b"org.ra2.engine.SetupActivity"]:
 require(field in badging,field.decode())
with zipfile.ZipFile(apk) as z,tempfile.TemporaryDirectory() as d:
 require(z.testzip() is None,'ZIP CRC')
 dex=z.read('classes.dex')
 for name in ['startLobbyTls','showLobbyUpdate','readLobbyLogin','saveLobbyLogin','forgetLobbyLogin','takeLobbyAuth','nativeKeepAutosave','nativeAudioFocusGain','org/libsdl/app/SDLActivity']:
  require(name.encode() in dex,name)
 for f in (root/'android/app/src/main/assets').iterdir():
  require(z.read('assets/'+f.name)==f.read_bytes(),f.name)
 for name,source in [('libmain.so','libmain.so'),('libSDL2.so','SDL2/libSDL2.so')]:
  test=Path(d)/name
  run(llvm/'llvm-strip.exe','--strip-unneeded','-o',test,root/'out/native'/source)
  require(z.read('lib/arm64-v8a/'+name)==test.read_bytes(),name+' matches locally compiled output')
 native=z.read('lib/arm64-v8a/libmain.so')
 for name in ['SDL_main','Java_org_ra2_engine_RA2Activity_nativeKeepAutosave','Java_org_ra2_engine_RA2Activity_nativeAudioFocusGain','connect_tls','CameoLibrary','readLobbyLogin','saveLobbyLogin','forgetLobbyLogin','font_zh.ttf','遭遇战','账户登录','搜索房间名','当前无需密码，可点击右侧按钮开启加密','房间将在大厅显示锁标志，加入时需要密码','加入加密房间']:
  require(name.encode() in native,ascii(name))
 print(run(llvm/'llvm-readelf.exe','--needed-libs',Path(d)/'libmain.so').decode(errors='replace'))
