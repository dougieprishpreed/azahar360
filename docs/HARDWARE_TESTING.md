# Hardware Testing

The diagnostic title is for a user-owned Xbox 360 that can launch unsigned
XEX files, such as an RGH or JTAG system. This project does not provide
console modification instructions.

1. Build with `bash tools/build/build_xbox360.sh 2`.
2. For the reviewed artifact, preserve
   `build/correction-xbox360/build-manifest.txt` and
   `build/correction-xbox360/default.xex` (SHA-256
   `b44b5c3e31c8d32910e53f9b6e6dbc9265b9cde0fb4a06d0ed3412f5647b632c`).
3. Copy the XEX to writable console storage on the `game:` drive, preferably
   its own directory with room for `game:/azahar360-selftest/` logs and test
   output.
4. Launch it from the dashboard. It samples controller 1 for about three
   seconds, then runs the portable and synthetic-core self-tests.
5. Read the `log_path=` line printed near the start of the log. The log is
   `<title>.log` in `game:\`; follow the exact path printed there.
6. Return that complete `.log` file and the build manifest.

The log must contain ABI, timer, and controller lines plus:

```text
azahar360 selftest: portable PASS checks=<positive> failures=0
azahar360 selftest: integration PASS checks=<positive> failures=0 frame_hash=<hex>
azahar360 diagnostic: clean exit
```

It also contains the build ID and pinned xSDK commit, pointer and `long`
sizes, byte order, timer elapsed milliseconds, periodic pad/stick samples,
and aggregate button state.

Building, linking, packing, or running under any emulator is not a physical
hardware pass. Hardware remains **not tested** until a real console log is
returned.
