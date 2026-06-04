# Benchmark Results

These results are generated from an actual local benchmark run.

- Input file: `data\large.log`
- Worker threads: `4`
- Buffered batch size: `2000`

| Mode | Time(s) | Lines | Throughput(lines/sec) | Improvement |
| --- | ---: | ---: | ---: | --- |
| Single-threaded | 1.6050 | 1000000 | 623050 | baseline |
| Threaded | 1.1739 | 1000000 | 851867 | 26.9% latency reduction |
| Buffered | 1.0832 | 1000000 | 923162 | 8.4% throughput improvement over threaded |
