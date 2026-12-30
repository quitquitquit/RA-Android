$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$env:PATH="$( (Get-Item ../toolchain/llvm-mingw-*/bin).FullName );$((Get-Item ../toolchain/cmake/bin).FullName);$env:PATH"
$env:RA2_INSTALL_DIR=(Get-Item ../RA2).FullName
cmake.exe -S . -B sim -G Ninja "-DCMAKE_CXX_COMPILER=clang++.exe" "-DCMAKE_BUILD_TYPE=Debug" "-DCMAKE_CXX_FLAGS_DEBUG=-O0 -g0" "-DCMAKE_PROJECT_INCLUDE=$PSScriptRoot/audit.cmake"
if($LASTEXITCODE){exit 1}
try{
cmake.exe --build sim --target ra2assets_tests -j 4
if($LASTEXITCODE){exit 1}
& ./sim/client/ra2assets_tests.exe --no-skip
$result=$LASTEXITCODE
} finally {cmake.exe -S . -B sim -U CMAKE_PROJECT_INCLUDE}
exit $result
