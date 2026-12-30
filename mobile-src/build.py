from pathlib import Path as P
import subprocess as sp, os, sys, tempfile, zipfile, shutil
src=P(__file__).resolve().parent
os.chdir(src)
t=src.parent/'toolchain'
sdk=t/'android-14'
jar=t/'android-34/android.jar'
jdk=next(t.glob('jdk-17*/bin'))
cm=t/'cmake/bin'
ndk=t/'android-ndk-r27c'
app=src/'android/app/src/main'
out=src/'out'
out.mkdir(exist_ok=True)
def run(*args,**kwargs):
 sp.run([str(a) for a in args],check=True,**kwargs)
def native():
 n=out/'native'
 run(cm/'cmake.exe','-S','android/app/jni','-B',n,'-G','Ninja','-DCMAKE_MAKE_PROGRAM='+str(cm/'ninja.exe'),'-DCMAKE_TOOLCHAIN_FILE='+(ndk/'build/cmake/android.toolchain.cmake').as_posix(),'-DANDROID_ABI=arm64-v8a','-DANDROID_PLATFORM=android-21','-DANDROID_STL=c++_shared','-DCMAKE_BUILD_TYPE=Release','-DRA2_VERSION=0.9.1','-DSDL2_SRC_DIR='+(t/'SDL2-2.30.9').as_posix(),'-DSDL_STATIC=OFF')
 run(cm/'cmake.exe','--build',n,'--target','main','--parallel',min(6,os.cpu_count() or 2))
def package(java_only):
 with tempfile.TemporaryDirectory(dir=out) as tmp:
  d=P(tmp)
  manifest=d/'AndroidManifest.xml'
  manifest.write_text((app/'AndroidManifest.xml').read_text(encoding='utf8').replace('<manifest ','<manifest package="org.ra2.engine" ',1),encoding='utf8')
  assets=d/'assets'
  shutil.copytree(app/'assets',assets)
  for f in ['LICENSE','THIRD_PARTY_NOTICES.md']:shutil.copy(f,assets)
  aapt=sdk/'aapt2.exe'
  run(aapt,'compile','--dir',app/'res','-o',d/'res.zip')
  apk=d/'unsigned.apk'
  run(aapt,'link','-o',apk,'-I',jar,'--manifest',manifest,'--java',d/'gen','--min-sdk-version','21','--target-sdk-version','34','--version-code','901000','--version-name','0.9.1','-A',assets,d/'res.zip')
  classes=d/'classes'
  classes.mkdir()
  run(jdk/'javac.exe','-encoding','UTF-8','--release','17','-classpath',jar,'-d',classes,*app.glob('java/**/*.java'),*d.glob('gen/**/*.java'))
  run(jdk/'jar.exe','cf',d/'code.jar','-C',classes,'.')
  run(jdk/'java.exe','-cp',sdk/'lib/d8.jar','com.android.tools.r8.D8','--lib',jar,'--min-api','21','--output',d,d/'code.jar')
  if java_only:return
  llvm=ndk/'toolchains/llvm/prebuilt/windows-x86_64'
  with zipfile.ZipFile(apk,'a',zipfile.ZIP_DEFLATED) as z:
   for f in d.glob('classes*.dex'):z.write(f,f.name)
   for f in [out/'native/libmain.so',out/'native/SDL2/libSDL2.so',llvm/'sysroot/usr/lib/aarch64-linux-android/libc++_shared.so']:
    run(llvm/'bin/llvm-strip.exe','--strip-unneeded','-o',d/f.name,f)
    z.write(d/f.name,'lib/arm64-v8a/'+f.name)
  run(sdk/'zipalign.exe','-f','4',apk,d/'aligned.apk')
  key=src.parent/'toolchain/local-debug.jks'
  if not key.exists():run(jdk/'keytool.exe','-genkeypair','-keystore',key,'-alias','local','-keyalg','RSA','-validity','3650','-dname','CN=Local Android Test','-storepass','android','-keypass','android')
  signer=[jdk/'java.exe','-jar',sdk/'lib/apksigner.jar']
  final=out/'mobile-0.9.1-test.apk'
  run(*signer,'sign','--ks',key,'--ks-pass','pass:android','--out',final,d/'aligned.apk')
  run(*signer,'verify','--verbose',final)
  run(sdk/'zipalign.exe','-c','4',final)
  print(final)
if '--java' not in sys.argv:native()
if '--native' not in sys.argv:package('--java' in sys.argv)
