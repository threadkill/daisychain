# Tests

This project uses a small CTest-based regression harness for the core library.

## Purpose

The current tests are aimed at catching execution-semantics regressions in `libdaisychain`, especially around:

- token delivery across nodes
- fan-in and fan-out behavior
- EOF handling
- bugs that previously occurred in real graphs

These are not GUI tests. They build graphs programmatically against the core library and verify output via temp files.

## Files

- `regression_tests.cpp`
  Contains the current regression test executable.
- `CMakeLists.txt`
  Builds the test executable and registers it with `ctest`.

## Build And Run

Enable testing in the active build directory:

```bash
cmake -S . -B build -DBUILD_TESTING=ON
```

Build the test executable:

```bash
cmake --build build --target daisychain_regression_tests -j4
```

Run all registered tests:

```bash
ctest --test-dir build --output-on-failure
```

## How The Harness Works

The executable in `regression_tests.cpp` is intentionally simple:

- each test is a normal C++ function
- failures throw an exception via `require(...)`
- `main()` runs all tests and returns non-zero on failure
- `ctest` treats the executable as a single test target

This keeps the barrier to entry low and avoids introducing a larger third-party test framework.

## Adding A New Regression Test

Add a new test function in `regression_tests.cpp`:

```cpp
void
test_some_behavior()
{
    TempDir temp_dir;

    Graph graph;
    // Build graph here
    // Execute graph here
    // Read output here
    // Assert expected behavior here
}
```

Register it in `main()`:

```cpp
failures += run_test ("some_behavior", test_some_behavior);
```

## Guidelines

- Prefer tests that mirror real failing graphs.
- Verify exact output whenever practical.
- Use temp files rather than shared paths.
- Keep tests focused on one behavior or regression.
- Favor core-library tests first; they are faster and easier to maintain than GUI tests.

## Good Candidates For Future Tests

- serialization round-trip of a graph
- `batch=true` behavior
- cycle detection and connect/disconnect behavior
- duplicate incoming edges to one input
- command node `STDOUT` outputfile behavior
- graph load/restore behavior for multi-input UI graphs if a non-GUI path becomes practical
