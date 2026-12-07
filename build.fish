#!/usr/bin/env fish

set BUILD_DIR build

rm -rf $BUILD_DIR

if not test -d $BUILD_DIR
    cmake -B $BUILD_DIR -DCMAKE_BUILD_TYPE=Release
    or exit 1
end

cmake --build $BUILD_DIR --parallel (nproc)
and echo "✓ Built: $BUILD_DIR/mediafinder"
