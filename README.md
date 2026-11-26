# Challenge Environment Bolts

For OpenRAC Going Commando NTSC-U, PAL or NTSC-U v2.00 on Windows x64. Import the ZIP with the OpenRAC launcher and place this add-on after NG++ and Challenge Bolt Streak when using them.

In Challenge Mode, a scenery drop gets the square root of the current bolt streak. A ×4 enemy streak gives ×2 on scenery, and ×9 gives ×3. This applies to direct Maktar and Endako drops and to the game's standard scripted scenery bursts. Regular enemy and crate bursts have their existing rules.

Direct drops also get stock Challenge Mode doubling and the NG++ run scale when enabled. Boosted scripted scenery uses the game's uncounted pickup mode. The level-wide earnings adjustment skips those drops, so the streak bonus keeps its value and stays out of the pacing score. NG++ payout rules still apply. Challenge Bolt Streak 0.2.0 or newer supplies the full active streak on Windows. The add-on can also use the stock streak on its own.

PAL was tested in-game. The two NTSC-U revisions use the matching OpenRAC data addresses. In-game tests for those revisions are pending.

## Build

The release uses OpenRAC mod API 1.36. The build requires CMake 3.24 or newer, a C++17 compiler, and Python 3 for fetching and packaging the SDK.

```sh
python tools/fetch_sdk.py
cmake -S . -B build
cmake --build build --config Release
python .sdk/openrac-mod-sdk-1.36.0/tools/package_mod.py build/package/rac2_environment_bolts -o dist
```

Run the tests with `ctest --test-dir build -C Release --output-on-failure`.
