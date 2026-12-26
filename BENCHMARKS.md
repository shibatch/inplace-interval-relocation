# In-place relocation experiments

The [README](README.md#benchmarks) compares two general implementations under the same 4 KiB scratch limit. This report explores how the schedules in the paper trade writes for fewer transfers. The [layout definitions](bench/README.md#layouts) give the block sizes and permutations. The structural results below come from the paper’s C++17 evaluation kit. They can be reproduced with `sh check.sh` in the paper’s `sample/` directory and the supplied input lists.

## Schedules and measures

- **Cycle** follows each cycle using a private temporary and no external scratch.
- **Snapshot** stops reduction when the first values of all remaining paths fit together in 4 KiB. It saves those values, then fills destinations in reverse path order.
- **Reuse** processes slices through the same 4 KiB buffer. It can write intermediate values back into the array. Unless specified otherwise, it stops at 4 MiB, 256 KiB and 32 KiB of active data before the final snapshot.
- **Rotate** exchanges two adjacent blocks using tiled exchanges and a final shift. It is specialized to this input shape and uses up to 4 KiB.
- **Full** saves the whole array before copying each source to its destination. It requires a second array and is shown separately as a reference without the scratch limit.

A **transfer** is one contiguous move in the executed program, including saves and restores. **Managed amplification** divides bytes written to the original array by the number of bytes to relocate. **Total amplification** adds scratch writes to the numerator. Both exclude private temporaries. A value of 1 means one byte written per byte to relocate.

## Effect of the schedule

| Layout | Schedule | Total amplification | Managed amplification | Transfers |
| --- | ---: | ---: | ---: | ---: |
| Coprime rotation | Cycle | 1.0000000 | 1.0000000 | 4,194,304 |
| Coprime rotation | Snapshot | 1.5000001 | 1.0000000 | 1,541 |
| Coprime rotation | Reuse | 1.5634769 | 1.0625003 | 1,552 |
| Fibonacci swap | Cycle | 1.0000000 | 1.0000000 | 24,157,818 |
| Fibonacci swap | Snapshot | 1.0001070 | 1.0000000 | 17,713 |
| Fibonacci swap | Reuse | 1.3105368 | 1.1552149 | 7,774 |
| Random 16 | Cycle | 1.0000000 | 1.0000000 | 8,947,245 |
| Random 16 | Snapshot | 1.0004208 | 1.0000000 | 804,380 |
| Random 16 | Reuse | 1.7052197 | 1.3523995 | 7,104 |
| Skew swap | Cycle | 1.0000000 | 1.0000000 | 4 |
| Skew swap | Snapshot | 1.0002441 | 1.0000000 | 6 |
| Skew swap | Reuse | 1.0002445 | 1.0000002 | 15 |
| Equal swap | Cycle | 1.0000000 | 1.0000000 | 6,291,456 |
| Equal swap | Snapshot | 1.5000000 | 1.0000000 | 12,288 |
| Equal swap | Reuse | 1.5000000 | 1.0000000 | 12,288 |

On Random 16, Reuse reduces the count from 804,380 to 7,104 while increasing managed writes by about 35%. On Skew swap, Cycle already uses four transfers. On Three blocks, merging the two adjacent translations before planning reduces Snapshot from 30,713,245 transfers to 8,213 and Reuse from 2,800,339 to 8,214.

## Checking the specialized exchange

The counting build records the source, destination and length of every move. On Equal swap, all three methods issue the same ordered trace of 4,096 three-move exchanges. On Fibonacci swap, Snapshot and Rotate differ by just two transfers, yet Rotate writes nearly three times as many bytes in total.

| Layout | Method | Transfers | Array bytes written | Scratch bytes written |
| --- | ---: | ---: | ---: | ---: |
| Equal swap | Rotate | 12,288 | 33,554,432 | 16,777,216 |
| Equal swap | Snapshot | 12,288 | 33,554,432 | 16,777,216 |
| Equal swap | Reuse | 12,288 | 33,554,432 | 16,777,216 |
| Fibonacci swap | Rotate | 17,715 | 48,308,869 | 24,153,636 |
| Fibonacci swap | Snapshot | 17,713 | 24,157,817 | 2,584 |
| Fibonacci swap | Reuse | 7,774 | 27,907,470 | 3,752,237 |
| Coprime rotation | Rotate | 1,539 | 6,291,454 | 2,097,152 |
| Coprime rotation | Snapshot | 1,541 | 4,194,303 | 2,097,152 |
| Coprime rotation | Reuse | 1,552 | 4,456,448 | 2,101,248 |

## Random 1024 under a 4 KiB limit

The input moves 555,226,614 bytes. Each threshold is a remaining volume in KiB at which Reuse starts another stage. The last stage always uses Snapshot. Peak scratch is the largest extent used at once. Extra array writes count bytes beyond the required single write per destination.

| Thresholds (KiB) | Peak scratch (B) | Transfers | Extra array writes (B) | Managed amplification | Total amplification |
| --- | ---: | ---: | ---: | ---: | ---: |
| None | 4,090 | 202,277,531 | 0 | 1.0000000 | 1.0000074 |
| 64 | 4,090 | 16,871,568 | 65,504 | 1.0001180 | 1.0002433 |
| 256 | 4,096 | 4,457,293 | 262,123 | 1.0004721 | 1.0009516 |
| 1024 | 4,096 | 1,514,574 | 1,048,186 | 1.0018879 | 1.0037831 |
| 4096 | 4,096 | 1,852,507 | 4,192,600 | 1.0075512 | 1.0151097 |
| 1024/64 | 4,096 | 1,188,321 | 1,112,320 | 1.0020034 | 1.0040141 |
| 4096/256/32 | 4,096 | 392,537 | 4,474,562 | 1.0080590 | 1.0161253 |
| 16384/1024/64 | 4,096 | 263,639 | 17,786,267 | 1.0320342 | 1.0640759 |

Keeping each input record intact would require at least 18,221,127 scratch bytes under the paper’s whole-record staging model. Splitting records makes the 4 KiB limit feasible. The threshold sequence determines how many provisional writes the schedule makes.

## Open paths

A wave copies destinations whose old values are no longer needed, then visits their predecessors. The first-return schedule instead reduces paths to the next positions still active, without the wave shortcut. The three captures come from Vulformer buffer relocations. The suffix counts input records. All four layouts admit a wave schedule without scratch.

| Layout | Open paths | Waves | Wave transfers | First-return transfers |
| --- | ---: | ---: | ---: | ---: |
| Gaps 64 | 499,975 | 496 | 9,033 | 4,184,656 |
| Capture-254 | 109,882,368 | 74 | 3,132 | 406,990,257 |
| Capture-261 | 53,232,128 | 59 | 2,326 | 273,309,428 |
| Capture-109 | 21,144,728 | 142 | 1,823 | 162,824,642 |

## Whole-record staging

When moves must stay intact, a dependency cycle can force entire sources into temporary storage. The lower bound comes from a set of weighted cycles whose combined weight on each record cannot exceed its length. A strongly connected component is a maximal group of mutually reachable records in the dependency graph. **Save shortest** repeatedly saves the shortest source in each cyclic component and recomputes the components. **Save all** saves every source in every cyclic component. The three columns count scratch bytes.

| Layout | Lower bound | Save shortest | Save all |
|---|---:|---:|---:|
| Skew swap | 1 | 1 | 16,777,217 |
| Fibonacci swap | 9,227,465 | 9,227,465 | 24,157,817 |
| Random 1024 | 18,221,127 | 184,227,154 | 555,226,614 |
| Gaps 64 | 4,746,623 | 10,879,290 | 36,601,945 |
| Capture-254 | 263,217,152 | 649,831,424 | 3,505,030,144 |
| Capture-261 | 183,332,864 | 592,565,248 | 3,527,783,424 |
| Capture-109 | 489,285,632 | 641,124,352 | 3,805,046,784 |

## Stored instructions and executed transfers

An entry identifies the first instruction of a program fragment. Loops can execute a stored instruction many times. **Unblocked** uses Snapshot with loop blocking and widest-first ordering disabled. Blocking combines adjacent iterations into wider moves. For Coprime rotation it reduces the executed transfer count from 4,186,117 to 1,541. These counts use the planner without the wave shortcut.

| Layout | Schedule | Instructions | Entries | Transfers |
|---|---:|---:|---:|---:|
| Equal swap | Cycle | 7 | 1 | 6,291,456 |
| Equal swap | Snapshot | 7 | 1 | 12,288 |
| Skew swap | Cycle | 8 | 1 | 4 |
| Skew swap | Snapshot | 8 | 5 | 6 |
| Fibonacci swap | Cycle | 92 | 1 | 24,157,818 |
| Fibonacci swap | Snapshot | 72 | 6 | 17,713 |
| Random 1024 | Cycle | 52,242 | 7 | 554,869,536 |
| Random 1024 | Snapshot | 74,337 | 2,499 | 202,277,531 |
| Capture-254 | Cycle | 17,493 | 12 | 1,005,785,088 |
| Capture-254 | Snapshot | 23,096 | 690 | 406,990,257 |
| Coprime rotation | Cycle | 11 | 1 | 4,194,304 |
| Coprime rotation | Unblocked | 11 | 6 | 4,186,117 |
| Coprime rotation | Snapshot | 23 | 6 | 1,541 |

## Plan size

The entries count path nodes and cycle descriptors after complete reduction. Each column reports the median of five permutations with seeds 100 through 104. Blocks have unit length, uniformly sampled lengths in the indicated range, or lengths obtained by cutting 16 MiB at uniformly chosen distinct positions.

| Blocks | 1 byte | 1–8 bytes | 1–65,536 bytes | 16 MiB total |
| --- | ---: | ---: | ---: | ---: |
| 16 | 2.00000 | 1.48485 | 0.00137 | 0.00005 |
| 64 | 2.00000 | 1.24828 | 0.00143 | 0.00017 |
| 256 | 2.00000 | 1.25433 | 0.00122 | 0.00064 |
| 1,024 | 2.00000 | 1.28079 | 0.00124 | 0.00224 |
| 4,096 | 2.00000 | 1.27820 | 0.00123 | 0.00765 |

## Execution time

The [measurement procedure](bench/README.md#update-both-reports-on-linux) regenerates this section. Each trial starts with the original input. **Build** includes planning and compilation. **Execute** covers replay or the direct routine. **Total** measures both together. Rotate and Full have no planning step. Each column shows the median and observed minimum–maximum in milliseconds, computed independently from the same trials. The median total need not equal the sum of the other medians.

The **standard** build uses library copy routines. The **shared loop** build uses the same overlap-safe byte loop for all methods. Compare methods within one build and suite. After one warm-up per method, execution order rotates over 12 measured rounds. The separate exchange check uses 42 rounds so that each method occupies each position 14 times. All output bytes are checked outside the timed region.

<!-- research:start -->
2026-12-26 · AMD Ryzen 9 7950X 16-Core Processor · logical CPU 2 · Linux 7.0.0-56-generic · g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0 · glibc 2.43 · C++17 `-O3`

### Planning policies, standard

| Layout | Method | Build (ms) | Execute (ms) | Total (ms) |
|---|---|---:|---:|---:|
| Coprime rotation | Cycle | 0.001 (0.001–0.002) | 82.554 (81.911–82.905) | 82.555 (81.912–82.907) |
| Coprime rotation | Snapshot | 0.002 (0.002–0.002) | 0.100 (0.099–0.108) | 0.101 (0.101–0.110) |
| Coprime rotation | Reuse | 0.003 (0.003–0.004) | 0.104 (0.103–0.109) | 0.108 (0.107–0.112) |
| Equal swap | Cycle | 0.006 (0.005–0.007) | 124.756 (124.618–126.272) | 124.763 (124.624–126.278) |
| Equal swap | Snapshot | 0.006 (0.006–0.007) | 2.174 (2.105–2.981) | 2.180 (2.111–2.989) |
| Equal swap | Reuse | 0.006 (0.005–0.008) | 2.156 (2.082–2.842) | 2.162 (2.087–2.848) |
| Fibonacci swap | Cycle | 0.010 (0.009–0.020) | 976.867 (973.452–1,091.084) | 976.877 (973.462–1,091.094) |
| Fibonacci swap | Snapshot | 0.012 (0.007–0.013) | 2.023 (1.823–2.103) | 2.034 (1.835–2.115) |
| Fibonacci swap | Reuse | 0.013 (0.010–0.018) | 1.212 (1.099–1.268) | 1.224 (1.110–1.284) |
| Skew swap | Cycle | 0.003 (0.002–0.005) | 0.209 (0.176–0.251) | 0.212 (0.179–0.255) |
| Skew swap | Snapshot | 0.002 (0.002–0.004) | 0.204 (0.173–0.247) | 0.206 (0.176–0.250) |
| Skew swap | Reuse | 0.005 (0.004–0.007) | 0.205 (0.177–0.243) | 0.209 (0.181–0.249) |
| Random 16 | Cycle | 0.037 (0.035–0.048) | 254.078 (253.848–255.669) | 254.120 (253.885–255.706) |
| Random 16 | Snapshot | 0.033 (0.030–0.048) | 21.938 (21.777–22.262) | 21.971 (21.809–22.310) |
| Random 16 | Reuse | 0.047 (0.045–0.059) | 0.398 (0.391–0.407) | 0.447 (0.442–0.466) |

### Planning policies, shared loop

| Layout | Method | Build (ms) | Execute (ms) | Total (ms) |
|---|---|---:|---:|---:|
| Coprime rotation | Cycle | 0.001 (0.001–0.002) | 85.492 (85.187–85.588) | 85.493 (85.188–85.589) |
| Coprime rotation | Snapshot | 0.002 (0.002–0.002) | 0.124 (0.124–0.129) | 0.126 (0.126–0.131) |
| Coprime rotation | Reuse | 0.003 (0.003–0.004) | 0.133 (0.132–0.137) | 0.136 (0.136–0.141) |
| Equal swap | Cycle | 0.006 (0.005–0.006) | 112.775 (112.444–113.051) | 112.780 (112.450–113.057) |
| Equal swap | Snapshot | 0.006 (0.005–0.007) | 1.191 (1.114–1.238) | 1.198 (1.121–1.244) |
| Equal swap | Reuse | 0.006 (0.006–0.007) | 1.174 (1.156–1.277) | 1.180 (1.162–1.284) |
| Fibonacci swap | Cycle | 0.011 (0.010–0.023) | 968.593 (964.653–972.916) | 968.603 (964.663–972.926) |
| Fibonacci swap | Snapshot | 0.012 (0.008–0.013) | 2.209 (1.881–2.319) | 2.220 (1.890–2.331) |
| Fibonacci swap | Reuse | 0.014 (0.012–0.017) | 1.035 (0.915–1.189) | 1.050 (0.929–1.206) |
| Skew swap | Cycle | 0.004 (0.002–0.005) | 3.777 (3.771–3.793) | 3.781 (3.773–3.796) |
| Skew swap | Snapshot | 0.003 (0.002–0.005) | 3.776 (3.770–3.791) | 3.779 (3.773–3.796) |
| Skew swap | Reuse | 0.006 (0.004–0.009) | 3.777 (3.772–3.791) | 3.782 (3.777–3.798) |
| Random 16 | Cycle | 0.039 (0.037–0.049) | 249.343 (249.083–270.199) | 249.381 (249.120–270.236) |
| Random 16 | Snapshot | 0.035 (0.031–0.036) | 21.171 (21.102–24.058) | 21.203 (21.137–24.091) |
| Random 16 | Reuse | 0.051 (0.046–0.061) | 0.454 (0.449–0.469) | 0.503 (0.495–0.521) |

### Reference routines, standard

| Layout | Method | Build (ms) | Execute (ms) | Total (ms) |
|---|---|---:|---:|---:|
| Coprime rotation | Rotate | — | 0.091 (0.090–0.092) | 0.091 (0.090–0.092) |
| Coprime rotation | Snapshot | 0.002 (0.002–0.002) | 0.100 (0.099–0.105) | 0.101 (0.100–0.106) |
| Coprime rotation | Reuse | 0.003 (0.003–0.004) | 0.105 (0.104–0.128) | 0.108 (0.107–0.132) |
| Coprime rotation | Full | — | 0.146 (0.145–0.153) | 0.146 (0.145–0.153) |
| Equal swap | Rotate | — | 1.659 (1.596–1.753) | 1.659 (1.596–1.753) |
| Equal swap | Snapshot | 0.007 (0.007–0.007) | 2.040 (1.931–2.083) | 2.048 (1.938–2.090) |
| Equal swap | Reuse | 0.006 (0.005–0.008) | 2.025 (1.933–2.078) | 2.032 (1.939–2.084) |
| Equal swap | Full | — | 3.150 (3.060–3.351) | 3.150 (3.060–3.351) |
| Fibonacci swap | Rotate | — | 1.249 (1.097–1.290) | 1.249 (1.097–1.290) |
| Fibonacci swap | Snapshot | 0.012 (0.010–0.017) | 2.099 (1.921–2.332) | 2.112 (1.932–2.345) |
| Fibonacci swap | Reuse | 0.013 (0.011–0.016) | 1.236 (1.162–1.321) | 1.249 (1.173–1.334) |
| Fibonacci swap | Full | — | 2.409 (2.311–2.680) | 2.409 (2.311–2.680) |
| Random 1024 | Reuse | 4.613 (4.589–4.648) | 85.942 (85.741–86.022) | 90.554 (90.358–90.631) |
| Random 1024 | Full | — | 77.097 (76.834–77.405) | 77.097 (76.834–77.405) |

### Reference routines, shared loop

| Layout | Method | Build (ms) | Execute (ms) | Total (ms) |
|---|---|---:|---:|---:|
| Coprime rotation | Rotate | — | 0.129 (0.128–0.133) | 0.129 (0.128–0.133) |
| Coprime rotation | Snapshot | 0.002 (0.002–0.002) | 0.124 (0.123–0.129) | 0.126 (0.125–0.131) |
| Coprime rotation | Reuse | 0.003 (0.003–0.004) | 0.140 (0.139–0.145) | 0.143 (0.143–0.148) |
| Coprime rotation | Full | — | 0.158 (0.150–0.165) | 0.158 (0.150–0.165) |
| Equal swap | Rotate | — | 0.868 (0.825–0.890) | 0.868 (0.825–0.890) |
| Equal swap | Snapshot | 0.007 (0.006–0.007) | 1.190 (1.133–1.243) | 1.197 (1.140–1.250) |
| Equal swap | Reuse | 0.007 (0.006–0.007) | 1.186 (1.116–1.230) | 1.193 (1.122–1.236) |
| Equal swap | Full | — | 3.622 (3.538–3.671) | 3.622 (3.538–3.671) |
| Fibonacci swap | Rotate | — | 1.242 (1.202–1.270) | 1.242 (1.202–1.270) |
| Fibonacci swap | Snapshot | 0.012 (0.011–0.013) | 2.127 (2.036–2.500) | 2.140 (2.048–2.512) |
| Fibonacci swap | Reuse | 0.014 (0.012–0.018) | 1.096 (1.020–1.198) | 1.113 (1.032–1.212) |
| Fibonacci swap | Full | — | 2.351 (2.285–2.528) | 2.351 (2.285–2.528) |
| Random 1024 | Reuse | 4.636 (4.604–4.772) | 87.161 (87.061–87.316) | 91.810 (91.703–92.087) |
| Random 1024 | Full | — | 78.649 (78.527–78.897) | 78.649 (78.527–78.897) |

### Additional layouts, standard

| Layout | Method | Build (ms) | Execute (ms) | Total (ms) |
|---|---|---:|---:|---:|
| Near-equal swap | Snapshot | 0.009 (0.006–0.010) | 1.569 (1.527–1.624) | 1.576 (1.536–1.633) |
| Near-equal swap | Reuse | 0.010 (0.009–0.015) | 1.619 (1.603–1.702) | 1.631 (1.613–1.716) |
| Near-equal swap | Full | — | 3.128 (3.021–3.218) | 3.128 (3.021–3.218) |
| Three blocks | Snapshot | 0.010 (0.007–0.015) | 1.602 (1.571–1.665) | 1.611 (1.579–1.673) |
| Three blocks | Reuse | 0.010 (0.008–0.020) | 1.844 (1.735–1.877) | 1.858 (1.745–1.887) |
| Three blocks | Full | — | 2.739 (2.652–2.865) | 2.739 (2.652–2.865) |
| Random 64 | Snapshot | 0.164 (0.162–0.220) | 51.045 (50.345–51.577) | 51.210 (50.510–51.798) |
| Random 64 | Reuse | 0.234 (0.225–0.241) | 2.320 (2.155–2.426) | 2.551 (2.396–2.662) |
| Random 64 | Full | — | 2.848 (2.786–2.982) | 2.848 (2.786–2.982) |
| Random 256 | Snapshot | 0.881 (0.851–1.103) | 931.875 (930.267–935.882) | 932.730 (931.140–936.919) |
| Random 256 | Reuse | 1.088 (1.050–1.130) | 16.457 (16.186–16.593) | 17.526 (17.309–17.698) |
| Random 256 | Full | — | 18.618 (18.453–19.339) | 18.618 (18.453–19.339) |

### Additional layouts, shared loop

| Layout | Method | Build (ms) | Execute (ms) | Total (ms) |
|---|---|---:|---:|---:|
| Near-equal swap | Snapshot | 0.009 (0.007–0.010) | 1.155 (1.097–1.188) | 1.165 (1.104–1.198) |
| Near-equal swap | Reuse | 0.012 (0.010–0.014) | 1.346 (1.274–1.408) | 1.358 (1.284–1.422) |
| Near-equal swap | Full | — | 3.560 (3.484–3.822) | 3.560 (3.484–3.822) |
| Three blocks | Snapshot | 0.011 (0.008–0.013) | 2.165 (2.072–2.219) | 2.175 (2.080–2.231) |
| Three blocks | Reuse | 0.012 (0.009–0.022) | 2.214 (2.121–2.300) | 2.226 (2.132–2.313) |
| Three blocks | Full | — | 3.306 (3.203–3.484) | 3.306 (3.203–3.484) |
| Random 64 | Snapshot | 0.168 (0.162–0.219) | 51.212 (50.577–53.071) | 51.382 (50.744–53.289) |
| Random 64 | Reuse | 0.241 (0.234–0.246) | 2.293 (2.226–2.373) | 2.533 (2.468–2.609) |
| Random 64 | Full | — | 3.404 (3.320–3.510) | 3.404 (3.320–3.510) |
| Random 256 | Snapshot | 0.944 (0.856–1.074) | 920.710 (919.606–944.232) | 921.635 (920.462–945.091) |
| Random 256 | Reuse | 1.066 (1.056–1.178) | 15.865 (15.697–16.000) | 16.949 (16.816–17.059) |
| Random 256 | Full | — | 18.851 (18.685–19.545) | 18.851 (18.685–19.545) |

### Exchange check, standard

| Layout | Method | Build (ms) | Execute (ms) | Total (ms) |
|---|---|---:|---:|---:|
| Equal swap | Rotate | — | 1.756 (1.655–1.901) | 1.756 (1.655–1.901) |
| Equal swap | Snapshot | 0.007 (0.005–0.008) | 2.103 (2.029–2.361) | 2.110 (2.036–2.368) |
| Equal swap | Reuse | 0.007 (0.005–0.008) | 2.075 (2.020–2.215) | 2.082 (2.027–2.222) |
| Fibonacci swap | Rotate | — | 1.152 (1.015–1.326) | 1.152 (1.015–1.326) |
| Fibonacci swap | Snapshot | 0.011 (0.007–0.035) | 2.018 (1.809–2.281) | 2.028 (1.819–2.291) |
| Fibonacci swap | Reuse | 0.013 (0.011–0.020) | 1.299 (1.143–1.423) | 1.313 (1.156–1.439) |

### Exchange check, shared loop

| Layout | Method | Build (ms) | Execute (ms) | Total (ms) |
|---|---|---:|---:|---:|
| Equal swap | Rotate | — | 0.871 (0.826–0.909) | 0.871 (0.826–0.909) |
| Equal swap | Snapshot | 0.007 (0.005–0.012) | 1.192 (1.130–1.272) | 1.199 (1.136–1.278) |
| Equal swap | Reuse | 0.007 (0.005–0.008) | 1.191 (1.138–1.244) | 1.198 (1.143–1.249) |
| Fibonacci swap | Rotate | — | 1.235 (1.195–1.286) | 1.235 (1.195–1.286) |
| Fibonacci swap | Snapshot | 0.012 (0.007–0.014) | 2.078 (1.943–2.451) | 2.090 (1.951–2.464) |
| Fibonacci swap | Reuse | 0.015 (0.012–0.022) | 1.084 (0.901–1.254) | 1.097 (0.913–1.273) |
<!-- research:end -->
