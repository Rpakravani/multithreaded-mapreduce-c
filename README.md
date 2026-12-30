# Multithreaded MapReduce in C

A MapReduce framework written in C with POSIX threads. You provide a `map` function and a `reduce` function, and the framework splits the work across threads, groups the results by key, and returns sorted output.

It follows the model from Google's [MapReduce paper](https://research.google/pubs/mapreduce-simplified-data-processing-on-large-clusters/), using threads on one machine in place of a cluster.

## Features

- **Parallel map and reduce stages**, each with its own configurable number of threads
- **Custom map and reduce functions**, passed in as function pointers
- **Even work splitting**, so chunk sizes never differ by more than one item
- **Synchronized shared storage** for results emitted by multiple threads
- **Sorted output**, ordered by key using `strcmp()`

## How It Works

```text
          input key-value pairs
                    |
        split into even chunks
          /         |         \
     map thread  map thread  map thread
          \         |         /
       intermediate key-value pairs
                    |
          sort and group by key
                    |
        split into even chunks
          /         |         \
  reduce thread reduce thread reduce thread
          \         |         /
         final output, sorted by key
```

1. **Map:** The input is divided into one chunk per map thread, keeping its original order. Each thread calls `map` once for every pair in its chunk.
2. **Group:** Once every map thread has finished, the intermediate pairs are sorted by key, and values that share a key are collected into a list.
3. **Reduce:** The groups are divided into one chunk per reduce thread. Each thread calls `reduce` once for every key in its chunk.
4. **Output:** The final pairs are sorted by key and stored in the caller's output buffer.

When the work doesn't divide evenly, the first chunks each take one extra item. For example, 10 items across 4 threads are split into chunks of 3, 3, 2, and 2.

## API

The public interface is declared in `include/interface.h`.

| Function | Called by | Purpose |
| --- | --- | --- |
| `mr_exec()` | Your program | Runs the full pipeline using your input, `map` and `reduce` functions, thread counts, and output buffer |
| `mr_emit_i()` | Your `map` function | Emits an intermediate key-value pair |
| `mr_emit_f()` | Your `reduce` function | Emits a final key-value pair |

The framework never inspects the input itself, so the same code can run any job that fits the map and reduce model.

### Limits

- Keys and values hold up to 15 characters each. Longer ones are cut off when emitted.
- Only one `mr_exec()` call can run at a time, because emitted results are kept in shared global storage.
- The caller frees the output: each entry's `value`, then `kv_lst`.

## Example: Word Count

In pseudocode, the two functions look like this:

```text
map(line_number, text):
    for each word in text:
        mr_emit_i(word, "1")

reduce(word, counts):
    mr_emit_f(word, number of items in counts)
```

Here is how two lines of text move through each stage:

| Stage | Data |
| --- | --- |
| Input | `("1", "red blue red")`, `("2", "blue green")` |
| Map | `("red", "1")`, `("blue", "1")`, `("red", "1")`, `("blue", "1")`, `("green", "1")` |
| Group | `("blue", ["1", "1"])`, `("green", ["1"])`, `("red", ["1", "1"])` |
| Reduce | `("blue", "2")`, `("green", "1")`, `("red", "2")` |

## Project Structure

```text
.
├── CMakeLists.txt
├── README.md
├── include/
│   └── interface.h     # Public API
└── src/
    ├── demo.c          # Word count example
    └── mapreduce.c     # Framework implementation
```

## Build

### Requirements

- C compiler (`clang` or `gcc`)
- CMake 3.10+
- POSIX threads (Linux or macOS)

### Compile

```bash
mkdir build
cd build
cmake ..
make
```

### Run

```bash
./mapreduce
```

The demo runs the word count example above with two map threads and two reduce threads:

```text
blue: 2
green: 1
red: 2
```
