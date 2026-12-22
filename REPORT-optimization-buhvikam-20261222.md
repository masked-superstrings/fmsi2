# FMSI 2 optimization on buhvikam (x86-64), 2026-12-22

What was made faster in `fmsi2` on branch `x86-rank` of this repository (seven commits, `4551bdc` to `55c454c`),
and how the result compares with the earlier versions on this computer. All numbers were measured on one machine
(buhvikam). Nothing has been pushed.

## Summary

Outputs are identical to those of the earlier versions in every run (MD5), and the index files are byte-identical
(format 2.0, same uid).

- **Queries on one thread.** Search time per k-mer on mtg-ilm, ec-pg and rna-ilm (ranges over the three datasets),
  against the previous tip of `x86-rank` (`6eeba8c`), and in parentheses against `main` (`e227f75`):

  | mode | k-mers present | k-mers absent | reads |
  |---|---:|---:|---:|
  | small | −48 to −50% (−42 to −43%) | −44 to −45% (−38 to −39%) | −22 to −31% (−25 to −33%) |
  | fast | −30 to −31% (−35 to −37%) | −28 to −31% (−34 to −36%) | −8 to −16% (−16 to −21%) |
  | xsmall | −18 to −21% (−50 to −51%) | −14 to −17% (−47 to −49%) | −8 to −10% (−42 to −49%) |

  The six earlier commits of `x86-rank` had made `small` 9–16% slower than `main` on k-mers on this machine. That
  loss is gone: `small` is now 38–43% faster than `main`.
- **Whole queries.** With reading, parsing and output (loading excluded), the times change by the same amounts,
  within 2 percentage points.
- **Loading the index:** 40–45% faster for xsmall, 70–76% for small, 68–70% for fast, and 58–59% for fast with the
  kLCP array (streaming). For example, rna-ilm small takes 0.96 s instead of 4.01 s.
- **Several threads** (mtg-ilm, wall-clock time per k-mer): 20–33% faster than `main` on 4 threads and 12–27% faster
  on 8. The gains shrink as threads are added, because the threads share the memory system.
- **Construction** (mtg-ilm, 6 threads): `index --small` takes 14.6 s instead of 20.8 s (−30%) and uses 11% less
  peak memory. `index --fast --lean` takes 42.6 s instead of 45.9 s (−7%).
- **Compared with FMSI**, the predecessor (`39c71a1`, the baseline of experiment 001), on sets of 1 M k-mers:
  FMSI 2 small is 17–21× faster on k-mers and 5–22× faster on reads (without the kLCP array). FMSI 2 fast is 21–47×
  faster.
- **Apple Silicon** was not measured. A static check of the arm64 code shows that one commit, `a160f25`, changes
  the k-mer search on the Mac. Its effect there should be measured with `mac_ab_bench.sh` (see the Apple Silicon
  section).

## Setup

- **Machine:** buhvikam: AMD Ryzen 5 3600 (Zen 2; 6 cores and 12 threads; two CCX of 3 cores with 16 MB of L3 each;
  512 KB of L2 per core), 32 GB RAM, Debian 12, Linux 6.1, gcc 12.2.
  - Compiler flags: `-O3 -march=native`, the defaults of the Makefile.
  - Transparent huge pages are set to `always`: about 93% of a loaded index sits on 2 MB pages.
  - `/aux` (indexes and query sets) is a rotating disk; `/` is an NVMe SSD.
  - The desktop session stayed on, with most applications closed.
  - The one-thread runs were pinned to one core (`taskset -c 1`). In every repetition the binaries ran one after
    another, so that a disturbance hits all of them alike.
- **Versions compared:**
  - `main` = `e227f75` (branch `main`);
  - `x86rank` = `6eeba8c`, the tip of `x86-rank` before this work. Its six commits (`d464ccd` to `6eeba8c`) bring:
    on x86-64, reads of only the prefetched lines of 256-byte blocks, an AVX2 count of the symbols of a block and
    BZHI for the portable code; NEON reads of only the prefetched lines where cache lines have 64 bytes;
    `FMSI2_FLAGS`; and tests of every rank path;
  - `final` = `55c454c`, the tip of `x86-rank` after the seven commits below.
- **Data:** benchmark A of experiment 001 of the paper repository. The indexes were built by
  `fmsi2 index --small -l` and `fmsi2 index --fast --lean -l`:

  | dataset | superstring | k-mers | `small.fmsi` | `fast.fmsi` |
  |---|---:|---:|---:|---:|
  | mtg-ilm | 476.4 M | 367.7 M | 167 MB | 335 MB |
  | ec-pg | 673.0 M | 551.0 M | 227 MB | 452 MB |
  | rna-ilm | 1,434.7 M | 690.9 M | 517 MB | 1,032 MB |

  Queries:
  - 8 M present k-mers (`pos-large`);
  - 8 M absent k-mers (`neg-large`);
  - reads (`sra-large`; for ec-pg, `reads-large`).

  The k-mer sets have one k-mer per FASTA record.
- **Modes** (as in experiment 012):
  - `xsmall`: `small.fmsi --extra-small` (256-byte blocks, Tunstall-coded mask);
  - `small`: `small.fmsi` (64-byte blocks, plain mask);
  - `fast`: `fast.fmsi` (both strands).

  Reads are streamed with `-S`; xsmall and small also use `-L`, which streams without the kLCP array.
- **Metrics**, taken from the statistics that fmsi2 prints:
  - `search_ns`: search and scan per k-mer, the metric experiment 012 reports;
  - `query_ns`: everything except loading (reading, parsing, search, output) per k-mer;
  - `load_s`: loading plus the prefix table.

  One thread, best of 3 repetitions.

## What was changed (7 commits on `x86-rank`)

The numbers below are for mtg-ilm on one thread, the best of 3 runs of all seven versions run one after another in
each repetition (`logs/buhvikam__x86perf/runs.chain.tsv`). Each commit message gives more detail and its own
numbers.

1. **`4551bdc` rank: count the symbols of the blocks by popcounts when loading.** Loading used to compute the rank
   counts stored in the blocks symbol by symbol; now it takes three popcounts per 8-byte word. Loading time: small
   1.45 → 0.45 s, xsmall 2.47 → 1.46 s, fast 3.03 → 1.01 s.
2. **`c41cc7a` rank: select the symbols of the AVX2 rank by masks of whole symbols.** The AVX2 count of a half block
   used a table of byte offsets and compared it with the bounds. Now it loads one mask per position (a 7 KiB table
   for 64-byte blocks), then counts with a PSHUFB nibble popcount and PSADBW, with no comparisons or branches.
   - small: −37% (present) and −38% (absent) on k-mers, −18% on reads;
   - fast: −29% and −27% on k-mers, −17% on reads;
   - xsmall: unchanged on k-mers, −5% on reads. Its 256-byte blocks need four vectors per rank.

   The arm64 code is unchanged.
3. **`ec8304b` query: correct the ranks of A for the sentinels without a branch.** xsmall k-mers −4% (present) and
   −6% (absent), small reads −3%, xsmall reads −2%. fast reads are 4% slower, consistently in every run: that index
   has two sentinels to compare with.
4. **`a160f25` lookup: pack the k-mers into a word on indexes of one strand too.** The batched search on packed
   words used to serve only the `--fast` index; it now serves `--small` and `--extra-small` too. Both orientations
   are tried in the same order as before, so the answers and the statistics are identical. A single-row interval
   needs one rank (with the row's symbol), a wider one two. The prefetches are placed so that nothing waits on the
   ranks of the current step. small −15% (present) and −11% (absent), xsmall −17% and −11%, fast −3% and −7%.
5. **`a31e71f` query: parse the blocks in place and hand them over without copies.** The reader moved every byte of
   the input about four times: it read 1 MiB at a time and cut 128 KiB blocks off the front. Now it reads one block
   and hands its buffer over. Parsing is done in place, and the presence output is sized once.
   - Per 40-byte record: reading 10.4 → 7.3 ns, parsing 27.5 → 15.4 ns, formatting 10.3 → 4.4 ns.
   - `query_ns`: −4% (small, present) to −16% (fast, absent).
   - Against the version before it, on several threads (`query_ns`): up to −15% on 4 threads, −8% to +2% on 8,
     and within ±2% on 12.
6. **`3819637` index: compute the kLCP array along with the BWT (one strand).** The separate kLCP pass kept an array
   of the (k−1)-mers of every fourth position (2 bytes per character). It is now merged into the BWT pass, which
   reads the text at each suffix anyway, comparing (k−1)-mers word by word. On mtg-ilm the two phases took
   5.24 + 3.22 s and the merged one takes 1.92 s; peak memory is 0.33 GiB lower. Superstrings with characters
   other than ACGT fall back to the old pass.
7. **`55c454c` index: prefetch the text in the LF-mapping of the lean construction.** On mtg-ilm the LF-anchor
   phase of `--fast --lean` takes 3.71 s instead of 6.70 s.

## Queries, one thread

Search time per k-mer (`search_ns`, ns), best of 3. The outputs were identical in every cell (MD5 of all runs).

| dataset | queries | mode | main | x86rank | final | final vs x86rank | final vs main |
|---|---|---|---:|---:|---:|---:|---:|
| mtg-ilm | present | xsmall | 1839.9 | 1161.6 | 925.0 | **−20%** | −50% |
|  | present | small | 667.4 | 773.8 | 388.3 | **−50%** | −42% |
|  | present | fast | 506.8 | 466.3 | 322.1 | **−31%** | −36% |
|  | absent | xsmall | 1060.4 | 657.2 | 542.4 | **−17%** | −49% |
|  | absent | small | 321.5 | 356.0 | 198.0 | **−44%** | −38% |
|  | absent | fast | 146.2 | 134.5 | 93.0 | **−31%** | −36% |
|  | reads | xsmall | 330.9 | 200.8 | 185.1 | **−8%** | −44% |
|  | reads | small | 114.9 | 110.2 | 86.4 | **−22%** | −25% |
|  | reads | fast | 50.5 | 47.2 | 39.8 | **−16%** | −21% |
| ec-pg | present | xsmall | 1878.3 | 1156.8 | 919.3 | **−21%** | −51% |
|  | present | small | 721.1 | 821.6 | 408.2 | **−50%** | −43% |
|  | present | fast | 532.9 | 484.9 | 337.1 | **−30%** | −37% |
|  | absent | xsmall | 924.7 | 582.1 | 484.2 | **−17%** | −48% |
|  | absent | small | 332.0 | 364.5 | 201.0 | **−45%** | −39% |
|  | absent | fast | 149.3 | 137.0 | 96.3 | **−30%** | −35% |
|  | reads | xsmall | 536.6 | 338.8 | 311.7 | **−8%** | −42% |
|  | reads | small | 196.8 | 189.4 | 144.7 | **−24%** | −26% |
|  | reads | fast | 37.3 | 34.4 | 31.5 | **−8%** | −16% |
| rna-ilm | present | xsmall | 2113.6 | 1273.8 | 1038.3 | **−18%** | −51% |
|  | present | small | 786.7 | 879.4 | 456.8 | **−48%** | −42% |
|  | present | fast | 537.7 | 499.8 | 347.7 | **−30%** | −35% |
|  | absent | xsmall | 1022.4 | 638.1 | 545.7 | **−14%** | −47% |
|  | absent | small | 341.6 | 372.1 | 208.2 | **−44%** | −39% |
|  | absent | fast | 129.2 | 119.7 | 85.8 | **−28%** | −34% |
|  | reads | xsmall | 1745.6 | 988.9 | 888.8 | **−10%** | −49% |
|  | reads | small | 635.1 | 615.7 | 426.4 | **−31%** | −33% |
|  | reads | fast | 63.0 | 57.6 | 50.4 | **−12%** | −20% |

Whole queries without loading (`query_ns`, ns per k-mer; reading, parsing, search and output):

| dataset | queries | mode | main | x86rank | final | final vs x86rank | final vs main |
|---|---|---|---:|---:|---:|---:|---:|
| mtg-ilm | present | xsmall | 1905.0 | 1225.5 | 966.6 | **−21%** | −49% |
|  | present | small | 723.9 | 829.8 | 422.2 | **−49%** | −42% |
|  | present | fast | 561.5 | 520.7 | 356.7 | **−31%** | −36% |
|  | absent | xsmall | 1123.5 | 717.5 | 580.8 | **−19%** | −48% |
|  | absent | small | 377.4 | 410.4 | 237.1 | **−42%** | −37% |
|  | absent | fast | 207.8 | 197.6 | 132.7 | **−33%** | −36% |
|  | reads | xsmall | 336.9 | 207.4 | 190.3 | **−8%** | −44% |
|  | reads | small | 119.1 | 115.0 | 89.2 | **−22%** | −25% |
|  | reads | fast | 53.8 | 50.8 | 42.4 | **−17%** | −21% |
| ec-pg | present | xsmall | 1943.0 | 1219.9 | 957.4 | **−22%** | −51% |
|  | present | small | 776.8 | 877.1 | 440.9 | **−50%** | −43% |
|  | present | fast | 586.5 | 538.6 | 370.4 | **−31%** | −37% |
|  | absent | xsmall | 985.2 | 641.9 | 520.1 | **−19%** | −47% |
|  | absent | small | 387.8 | 417.6 | 236.6 | **−43%** | −39% |
|  | absent | fast | 209.3 | 197.5 | 139.5 | **−29%** | −33% |
|  | reads | xsmall | 540.2 | 343.8 | 315.6 | **−8%** | −42% |
|  | reads | small | 201.7 | 193.6 | 146.9 | **−24%** | −27% |
|  | reads | fast | 40.4 | 37.5 | 33.6 | **−10%** | −17% |
| rna-ilm | present | xsmall | 2176.7 | 1336.4 | 1077.0 | **−19%** | −51% |
|  | present | small | 843.2 | 935.0 | 489.6 | **−48%** | −42% |
|  | present | fast | 591.2 | 554.9 | 383.2 | **−31%** | −35% |
|  | absent | xsmall | 1086.7 | 700.2 | 583.6 | **−17%** | −46% |
|  | absent | small | 396.7 | 426.6 | 248.3 | **−42%** | −37% |
|  | absent | fast | 194.2 | 183.9 | 127.4 | **−31%** | −34% |
|  | reads | xsmall | 1750.6 | 993.2 | 891.9 | **−10%** | −49% |
|  | reads | small | 640.1 | 619.6 | 430.3 | **−31%** | −33% |
|  | reads | fast | 66.2 | 60.8 | 52.4 | **−14%** | −21% |

Loading (`load_s`: the index and the prefix table, from the same runs; one thread):

| dataset | mode | main | x86rank | final | final vs x86rank |
|---|---|---:|---:|---:|---:|
| mtg-ilm | xsmall | 2.44 s | 2.44 s | 1.45 s | **−41%** |
|  | small | 1.39 s | 1.45 s | 0.44 s | **−70%** |
|  | fast | 2.91 s | 3.02 s | 0.98 s | **−68%** |
|  | fast, reads (with the kLCP array) | 3.34 s | 3.43 s | 1.39 s | **−59%** |
| ec-pg | xsmall | 3.53 s | 3.51 s | 2.10 s | **−40%** |
|  | small | 1.97 s | 2.05 s | 0.62 s | **−70%** |
|  | fast | 4.05 s | 4.20 s | 1.34 s | **−68%** |
|  | fast, reads (with the kLCP array) | 4.87 s | 4.99 s | 2.11 s | **−58%** |
| rna-ilm | xsmall | 6.66 s | 6.64 s | 3.62 s | **−45%** |
|  | small | 3.86 s | 4.01 s | 0.96 s | **−76%** |
|  | fast | 8.52 s | 8.79 s | 2.64 s | **−70%** |
|  | fast, reads (with the kLCP array) | 10.30 s | 10.44 s | 4.28 s | **−59%** |

## Queries, several threads

mtg-ilm, `query_ns` (wall-clock time per k-mer, loading excluded), best of 3. The runs on 4 and 8 threads could use
all 12 hardware threads (`taskset -c 0-11`); the one-thread rows are those of the tables above.

| queries | mode | threads | main | x86rank | final | final vs x86rank | final vs main |
|---|---|---:|---:|---:|---:|---:|---:|
| present | small | 1 | 723.9 | 829.8 | 422.2 | **−49%** | −42% |
|  |  | 4 | 211.2 | 231.2 | 141.4 | **−39%** | −33% |
|  |  | 8 | 134.4 | 149.8 | 98.1 | **−35%** | −27% |
|  | fast | 1 | 561.5 | 520.7 | 356.7 | **−31%** | −36% |
|  |  | 4 | 171.1 | 158.4 | 120.3 | **−24%** | −30% |
|  |  | 8 | 110.0 | 102.7 | 87.6 | **−15%** | −20% |
| absent | small | 1 | 377.4 | 410.4 | 237.1 | **−42%** | −37% |
|  |  | 4 | 114.9 | 126.4 | 82.9 | **−34%** | −28% |
|  |  | 8 | 74.8 | 83.4 | 58.2 | **−30%** | −22% |
|  | fast | 1 | 207.8 | 197.6 | 132.7 | **−33%** | −36% |
|  |  | 4 | 70.6 | 66.3 | 47.4 | **−29%** | −33% |
|  |  | 8 | 42.5 | 42.7 | 36.3 | **−15%** | −15% |
| reads | small | 1 | 119.1 | 115.0 | 89.2 | **−22%** | −25% |
|  |  | 4 | 34.2 | 32.7 | 26.1 | **−20%** | −24% |
|  |  | 8 | 20.6 | 20.1 | 16.3 | **−19%** | −21% |
|  | fast | 1 | 53.8 | 50.8 | 42.4 | **−17%** | −21% |
|  |  | 4 | 16.0 | 14.8 | 12.8 | **−14%** | −20% |
|  |  | 8 | 10.6 | 10.4 | 9.3 | **−11%** | −12% |

For `final`, 4 threads make the queries 2.8–3.4 times as fast as one thread, and 8 threads 3.7–5.5 times. Going
from 8 to 12 threads (the second hardware thread of each core) gains little. In a separate comparison
(`bench.io2.t8.txt`, `bench.io2.t12.txt`), the k-mer queries were no faster on 12 threads than on 8 (−1% to +9%),
and reads were 5–11% faster. A second thread on a core adds little to searches that wait on random accesses to
memory.

## Construction

mtg-ilm, 6 threads (`-t 6`, `taskset -c 0-5`), the index written to the NVMe disk. Times are the best of 3 runs;
the totals of the three runs were 20.8, 21.2 and 22.2 s (x86rank) and 14.6, 14.6 and 14.7 s (final) for `--small`,
and 45.9, 46.4 and 47.2 s (x86rank) and 42.6, 43.3 and 43.4 s (final) for `--fast --lean`. Peak memory is the
largest of the 3 runs (GNU time, `%M`). Construction was compared between `x86rank` and `final` only.

| index | phase | x86rank | final | change |
|---|---|---:|---:|---:|
| `index --small -l` | total | 20.75 s | 14.57 s | **−30%** |
| | suffix array (libsais) | 7.86 s | 8.12 s | +3% |
| | BWT and mask + kLCP | 3.22 + 5.24 s | 1.92 s (one pass) | −77% |
| | writing | 3.76 s | 3.87 s | +3% |
| | peak memory | 3.17 GiB | 2.83 GiB | −11% |
| `index --fast --lean -l` | total | 45.91 s | 42.59 s | **−7%** |
| | LF anchors (strand x) | 6.70 s | 3.71 s | −45% |
| | other phases | 39.20 s | 38.88 s | −1% |
| | peak memory | 3.33 GiB | 3.33 GiB | 0% |

The files written by the two versions are identical (`.fmsi` and `.fmsi.klcp`, for both indexes) apart from the
version string in META. The uid is the same.

## Compared with FMSI (the predecessor)

FMSI is commit `39c71a1` of `fmsi` (v0.4.0-8), the baseline of experiment 001. It was compiled with its own flags
(`-O2`) and also with `-march=native`. It ran the 1 M query sets of experiment 001: `pos` and `neg` as lookups, and
the reads (`sra`; ec-pg: `reads`) streamed. Its time per k-mer is the best wall-clock time minus that of a run with
an empty query file. FMSI 2 (`final`) is given as `query_ns` on the same sets. Times are in ns per k-mer, one thread,
best of 3.

| dataset | queries | FMSI (`-O2`) | FMSI (`-march=native`) | FMSI 2 xsmall | FMSI 2 small | FMSI 2 fast | FMSI (`-O2`) / FMSI 2 small | FMSI (`-O2`) / FMSI 2 fast |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| mtg-ilm | present | 8648 | 7528 | 1078 | 475 | 405 | **18.2×** | 21.3× |
|  | absent | 5306 | 4334 | 670 | 250 | 144 | **21.2×** | 36.8× |
|  | reads | 2233 | 1871 | 206 | 100 | 47 | **22.4×** | 47.3× |
| ec-pg | present | 9075 | 8127 | 1076 | 490 | 418 | **18.5×** | 21.7× |
|  | absent | 5549 | 4626 | 595 | 260 | 149 | **21.3×** | 37.3× |
|  | reads | 1624 | 1500 | 350 | 167 | 37 | **9.7×** | 43.5× |
| rna-ilm | present | 9599 | 8532 | 1224 | 557 | 430 | **17.2×** | 22.3× |
|  | absent | 5678 | 4757 | 663 | 281 | 141 | **20.2×** | 40.2× |
|  | reads | 2682 | 2335 | 1004 | 494 | 58 | **5.4×** | 45.9× |

The FMSI 2 small and xsmall rows for reads stream without the kLCP array (`-S -L`).

## Correctness

- **Outputs:** the MD5 of the output was the same across all versions in every cell of the tables above. In the
  comparisons of the search changes, fmsi2's statistics (k-mers, found, steps per k-mer, searches) were also
  identical. This covered 65 combinations of mode and query set on mtg-ilm-20M: xsmall, small and fast; `query`
  and `lookup`; `-b 1/7/100`; `-S` and `-S -L`; 4 threads; blocks of 997 bytes.
- **Parser:** 612 runs on generated FASTA, FASTQ and gzip inputs, with:
  - comments, tabs, CRLF line ends and empty lines;
  - multi-line sequences, `@` headers, junk before the first record;
  - no final newline, or a header at the very end;
  - FASTA followed by FASTQ.

  The old and new binaries agree in every run. The old kseq-based reader (`f53bbb3`) agrees too, with one
  exception that predates this work: it skipped a malformed FASTQ record and went on, while the current code stops
  at the first error, as a whole-file parse does.
- **Index files:** byte-identical to those of the previous version apart from the version string in META, with the
  same uid. Checked for:
  - small and fast, on mtg-ilm and mtg-ilm-20M;
  - k = 31, 41 and 63;
  - QSufSort;
  - a superstring with N, which takes the fallback kLCP pass.
- **Tests:** all pass:
  - `make test` (47 tests);
  - `make -C tests rank-paths-test` (AVX2, word-wise and scalar rank; lines of 64 and 128 bytes);
  - `make -C tests reference-test-quick` (27 masked superstrings, 50.2 M checks, 0 failed).

## Apple Silicon

### Static check

The FMSI 2 sources (`main.cpp`) were compiled for the M1 at each commit with
`zig c++ -target aarch64-macos -mcpu=apple_m1 -O3` (clang), and the functions were compared
(`logs/buhvikam__x86perf/asm_arm64_chain.txt`):

| change | arm64 code |
|---|---|
| `main` → `6eeba8c` (the six earlier commits) | 21 functions differ only in register allocation or order. Real changes: the usage and version texts, and 3 fewer instructions in one streaming instance |
| `4551bdc` popcount finalize | only `finalize` (193 → 123 instructions): loading should get faster |
| `c41cc7a` AVX2 masks | identical |
| `ec8304b` sentinels | a few instructions in `lookup_batch` and `lookup_streaming` |
| `a160f25` lookup_words | **the k-mer search changes.** small and xsmall k-mers now use `lookup_words`, as `--fast` did; the `--fast` path has fewer instructions (768 → 534 for 64-byte blocks) |
| `a31e71f` I/O | the reader, the parser and the formatter (portable code) |
| `3819637`, `55c454c` | construction only (portable code) |

The NEON rank itself is untouched. It is not measured whether `a160f25` is as good on the M1 as on Zen 2. If small
or xsmall k-mers turn out slower there, the dispatch of `a160f25` can be limited to x86-64. The arm64 path would
then use the one-strand search of `6eeba8c` again, which this commit removed.

### Measuring on the Mac: `mac_ab_bench.sh`

The script is
`/aux/vesely/ms-master/fmsi2-paper/experiments/001_fmsi2_vs_fmsi/logs/buhvikam__x86perf/scripts/mac_ab_bench.sh`
(bash 3.2; it needs `python3`, `bc` and the usual build tools). It follows the protocol of experiment 012:
- it builds each revision in a worktree of its own under `<work>/src` (sdsl-lite once);
- it builds the indexes `small` and `fast` with the first revision;
- it runs xsmall, small and fast on present k-mers, absent k-mers and reads, on one thread, the revisions one after
  another in each repetition;
- it checks that the outputs of all revisions are identical;
- it writes `runs.tsv` and `summary.tsv`: the best `search_ns`, `query_ns` and `load_s` of each revision, and their
  ratios to the first revision.

```bash
# On the Mac, in a clone of fmsi2. The branch is not on GitHub yet, so fetch it from buhvikam
# (use the host name your ssh configuration gives it):
git -C ~/fmsi2 fetch ssh://buhvikam/aux/vesely/ms-master/fmsi2-fork x86-rank:x86-rank-buhvikam
scp buhvikam:/aux/vesely/ms-master/fmsi2-paper/experiments/001_fmsi2_vs_fmsi/logs/buhvikam__x86perf/scripts/mac_ab_bench.sh .
# EXP001: experiment 001 with its data/ and queries/ (those of the M1 runs of experiment 012)
EXP001=~/fmsi2-paper/experiments/001_fmsi2_vs_fmsi ./mac_ab_bench.sh ~/fmsi2 ~/fmsi2-ab e227f75 6eeba8c x86-rank-buhvikam
# afterwards
rm -rf ~/fmsi2-ab && git -C ~/fmsi2 worktree prune
```

The paths `~/fmsi2`, `~/fmsi2-paper` and `~/fmsi2-ab` are examples. The defaults are dataset mtg-ilm, the `-large`
query sets of experiment 012, and 3 repetitions. They can be changed with `DATASETS="mtg-ilm ec-pg rna-ilm"`,
`SETS=small` (the 1 M sets), `REPS` and `QTHREADS="1 8"` (also runs the queries on 8 threads). The rows to look at
in `summary.tsv` are those of `55c454c`: `search_vs_first` and `query_vs_first` against `e227f75` (`main`), and the
rows of `6eeba8c`, which separate the earlier commits from these seven. For a quick check:
`DATASETS=mtg-ilm-20M SETS=small REPS=1`.

The script was tested here end to end, with `md5 -q` replaced by `md5sum`, on mtg-ilm-20M with the small sets,
1 repetition, `e227f75` against `55c454c`. Both revisions built, both indexes were built, the outputs were
identical and the summary was written. As a sanity check of the numbers (unpinned runs), the search time changed
by −47 to −49% (xsmall), −43 to −48% (small) and −36 to −40% (fast) on k-mers, and by −20 to −46% on reads.

## Tried and dropped

- Prefetching the superblock counts: 3–5% slower in every mode.
- Splitting the slots of the batched search into narrow, wide and event passes: fewer instructions and fewer
  simulated mispredictions, but slower.
- Deferring the end checks of a step to the next round: slower, and it changes the statistics.
- A table of patterns for the rank, and a superblock index by shift: no difference.
- Placing the prefetches of the streaming loop as in the k-mer search: within noise (reads −1% to +1%), not kept.
- Batch sizes other than 32: 32, the default, stayed the best on the full index.
- Reading 1 MiB at a time with the buffer hand-over of `a31e71f`: 5–18% slower on 8–12 threads, because the
  remainder of each read was copied per block. Reading only up to the block size fixed it; that is what was
  committed.

## Not done, and suggestions

- **xsmall loading** (mtg-ilm: 1.45 s, against 0.44 s for small). `build_stream` of the Tunstall-coded mask reads
  and decompresses the stored mask twice, and parses it sequentially. A single pass, or parsing chunks in
  parallel, would remove most of the extra second.
- **Huge pages where THP is set to `madvise`** (for example, the default of Ubuntu). Here THP is `always` and the
  index already sits on 2 MB pages. On a `madvise` system, an `madvise(MADV_HUGEPAGE)` on the large arrays
  (`aligned_array`) would avoid a TLB miss per step. This cannot be measured here.
- **The lean `--fast` construction on a slow disk.** Its temporary suffix arrays (2 × 4 bytes per character) go next
  to the index. On `/aux` (HDD), the rna-ilm build took 268 s, of which 100 s went to the merge that reads them
  back. An option for their directory (or `$TMPDIR`) would help when the index is written to a slow disk.
- **Streaming of reads** gained the least (−8 to −31%). Its loop (failed extensions and kLCP restarts) is unchanged
  apart from `ec8304b`, and is the next place to look.
- **More threads:** beyond 8 threads nothing is gained on this 6-core machine (see Queries, several threads).

## Reproducing

All paths are on buhvikam. In `/aux/vesely/ms-master/fmsi2-paper/experiments/001_fmsi2_vs_fmsi/`:
- the binaries are in `bin/`: `fmsi2.main`, `fmsi2.x86rank`, `fmsi2.final`, `fmsi2.c1` to `fmsi2.c5` (the commits
  `4551bdc` to `a31e71f`, built from identical trees before their messages were reworded), and
  `fmsi-baseline.released` and `fmsi-baseline.native` (FMSI);
- the logs and the tables of all runs are in `logs/buhvikam__x86perf/` (ignored by git);
- the scripts are in `logs/buhvikam__x86perf/scripts/`.

```bash
S=/aux/vesely/ms-master/fmsi2-paper/experiments/001_fmsi2_vs_fmsi/logs/buhvikam__x86perf/scripts
$S/build_variant.sh <commit> <name>     # bin/fmsi2.<name> from a commit of fmsi2-fork (worktree under build/)
$S/build_variant.sh BASELINE released   # FMSI 39c71a1 with its own flags
$S/build_variant.sh BASELINE native native   # ... and with -march=native
$S/bench.py main x86rank final -d mtg-ilm,ec-pg,rna-ilm -m xsmall,small,fast -q present,absent,reads -r 3 -c 1 -o runs.tsv
$S/bench.py main x86rank final -d mtg-ilm -m small,fast -t 4 -c 0-11 -r 3        # several threads
$S/same.sh mtg-ilm-20M "small xsmall fast small-S-L fast-S" "pos neg mut sra reads" x86rank final
$S/fmsi1_bench.py released 3 1 mtg-ilm:pos:lookups mtg-ilm:neg:lookups mtg-ilm:sra:streaming
$S/samebody.py <fmsi2 binary> <a.fmsi> <b.fmsi>   # index files equal apart from the version string
```
