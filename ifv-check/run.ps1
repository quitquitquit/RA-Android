$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$llvm=(Get-Item ../toolchain/llvm-mingw-*/bin).FullName
$cm=(Get-Item ../toolchain/cmake/bin).FullName
$env:PATH="$llvm;$cm;$env:PATH"
$env:RA2_INSTALL_DIR=(Get-Item ../RA2).FullName
cmake.exe -S . -B sim -G Ninja "-DCMAKE_CXX_COMPILER=clang++.exe" "-DCMAKE_BUILD_TYPE=Debug" "-DCMAKE_CXX_FLAGS_DEBUG=-O0 -g0"
if ($LASTEXITCODE) {exit 1}
cmake.exe --build sim --target ra2assets_tests -j 4
if ($LASTEXITCODE) {exit 1}
& ./sim/client/ra2assets_tests.exe '--test-case=*IFV*,harvest:*,repair:*' --no-skip
exit $LASTEXITCODE


