# rustfetch test suite

Copied from `hakergeniusz/rustfetch` (`main`) with a small wrapper binary so
the same tests run against bloodfetch.

The wrapper (`src/main.rs`) executes `bloodfetch` and passes every argument
and environment variable through. It defaults to `../../bloodfetch`; set
`BLOODFETCH_BIN` to override the binary.

Run the standard bloodfetch scenario:

```sh
cargo test --manifest-path tests/rustfetch/Cargo.toml
```

Run the byte-for-byte rustfetch scenario:

```sh
BLOODFETCH_RUSTFETCH_PARITY=1 cargo test --manifest-path tests/rustfetch/Cargo.toml
```

In the standard scenario the few rustfetch-specific expectations (identity
strings, default linewrap and OS config format behavior) are renamed or
relaxed to match bloodfetch's standard fastfetch 2.73.1-compatible defaults.
With `BLOODFETCH_RUSTFETCH_PARITY=1`, bloodfetch matches rustfetch 0.2.11
byte-for-byte, including its `RUSTFETCH_PARITY_VERSION` mode.
