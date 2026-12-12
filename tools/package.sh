#!/bin/sh
# Builds the app, runs the tests and makes dist/OneLib-<version>-macOS.zip
set -e
cd "$(dirname "$0")/.."
version=$(sed -n 's/^project(OneLib VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
name="OneLib-$version-macOS"
cmake -B build -G Xcode
cmake --build build --config Release --target OneLib OneLibTests
ctest --test-dir build -C Release --output-on-failure
rm -rf "dist/$name" "dist/$name.zip"
mkdir -p "dist/$name"
ditto build/OneLib_artefacts/Release/OneLib.app "dist/$name/OneLib.app"
codesign --force --sign - "dist/$name/OneLib.app"
cat > "dist/$name/INSTALL.txt" <<EOF
OneLib $version - librarian for the Moog One, macOS (Apple silicon)

Install
  OneLib.app  -> /Applications

This build is not notarized by Apple. macOS will say it "cannot be opened"
or is "damaged" after downloading. To allow it, run once in Terminal:

  xattr -dr com.apple.quarantine /Applications/OneLib.app

Your library is kept in ~/Library/Application Support/OneLib/
Source and docs: https://github.com/jmfreeland/OneLib
EOF
ditto -c -k --keepParent "dist/$name" "dist/$name.zip"
echo "Made dist/$name.zip"
