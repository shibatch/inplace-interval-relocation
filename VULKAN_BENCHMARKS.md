# Vulkan relocation benchmarks

The [Vulkan sample](vulkan/README.md) describes the build, API, device requirements, and reproduction commands. These measurements use the standalone port of Vulformer [PR #512](https://github.com/shibatch/vulformer/pull/512).

## Single-copy baseline on the RTX 5060 Ti

The [README comparison](README.md#auto-vs-full-on-the-rtx-5060-ti) uses the `large` suite on NVIDIA 595.112.07. Each layout has one warm-up and three timed trials per method, rotating the order. Times are medians in ms. Plan includes command recording. Exec includes submission and waiting for completion. GPU uses device timestamps. Allocation, input restoration and verification are outside the timers.

### Building the 4 GB layouts

The target is **4,000,000,000 moved bytes**. This lets Disjoint copy fit both 4 GB backings and the 8 GB snapshot on the 16 GB device. The [4 GiB boundary experiment](#upload-order-at-4-gib) uses a different size, 4,294,967,296 bytes.

- Equal swap exchanges two 2 GB halves. Skew swap and Single cycle both move the last 4 B word to the front at this size. We timed them independently. Near-equal swap adds one word to the first half, giving 4,000,000,004 bytes.
- Fibonacci swap uses the original Fibonacci ratio with coprime word counts (381,966,011 and 618,033,989). The scaled lengths are no longer consecutive Fibonacci numbers. Coprime rotation also preserves coprimality. The six shifts keep the indicated displacement and move 4 GB.
- For the remaining layouts, the generator rounds cumulative lengths, then rebuilds offsets independently in source and destination order. It scales gaps proportionally. Aligned layouts round to 4 KiB units, giving 4,000,002,048 bytes. Random, Gaps and Three blocks use 4 B words. Capture labels identify the source trace. The scaled captures preserve each original length and offset modulo 16, including source offsets that were unaligned.

**Copy bytes** sums the backing extents, including gaps and destination-only ranges. **Full bytes** adds the nonidentity intervals written to their destinations (**Moved bytes**). Each column counts bytes written. The same number of bytes is read. Copy leaves the data in separate storage.

**Logical write rates** divide bytes written by median Exec time, using decimal GB/s. Auto counts all backing writes, including provisional writes, plus every external scratch write. Shared memory writes are excluded. Copy counts the full snapshot once. Cache reuse means these counters cannot tell us how many bytes reached VRAM.

<!-- copy:start -->

| Layout | Copy bytes | Moved bytes | Full bytes | Copy Plan | Copy Exec | Copy GPU |
| --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | 4,000,002,048 | 4,000,002,048 | 8,000,004,096 | 0.2928 | 20.580 | 20.522 |
| Aligned 256 seed 20261226 | 4,000,002,048 | 4,000,002,048 | 8,000,004,096 | 0.2843 | 20.569 | 20.505 |
| Aligned 256 seed 20261227 | 4,000,002,048 | 4,000,002,048 | 8,000,004,096 | 0.2880 | 20.568 | 20.513 |
| Aligned 256 seed 512 | 4,000,002,048 | 4,000,002,048 | 8,000,004,096 | 0.2825 | 20.589 | 20.529 |
| Capture-109 | 4,601,565,168 | 4,000,000,000 | 8,601,565,168 | 0.2892 | 23.523 | 23.456 |
| Capture-254 | 4,673,076,528 | 4,000,000,000 | 8,673,076,528 | 0.2505 | 24.090 | 24.033 |
| Capture-261 | 4,678,486,144 | 4,000,000,000 | 8,678,486,144 | 0.2929 | 23.898 | 23.833 |
| Coprime rotation | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2922 | 20.604 | 20.542 |
| Disjoint copy | 8,000,000,000 | 4,000,000,000 | 12,000,000,000 | 0.2913 | 40.639 | 40.511 |
| Equal swap | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2894 | 20.586 | 20.539 |
| Fibonacci swap | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2977 | 20.566 | 20.504 |
| Gaps 64 | 4,055,626,112 | 4,000,000,000 | 8,055,626,112 | 0.2934 | 20.831 | 20.782 |
| Left shift 1048576 B | 4,001,048,576 | 4,000,000,000 | 8,001,048,576 | 0.2900 | 20.621 | 20.523 |
| Left shift 256 B | 4,000,000,256 | 4,000,000,000 | 8,000,000,256 | 0.2883 | 20.453 | 20.405 |
| Left shift 4096 B | 4,000,004,096 | 4,000,000,000 | 8,000,004,096 | 0.2854 | 20.388 | 20.341 |
| Near-equal swap | 4,000,000,004 | 4,000,000,004 | 8,000,000,008 | 0.2940 | 20.531 | 20.466 |
| Random 1024 | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2833 | 20.590 | 20.514 |
| Random 16 | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2860 | 20.459 | 20.400 |
| Random 256 | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2882 | 20.411 | 20.357 |
| Random 64 | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2911 | 20.476 | 20.410 |
| Random 64 seed 20261226 | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2851 | 20.589 | 20.515 |
| Random 64 seed 20261227 | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2889 | 20.580 | 20.516 |
| Random 64 seed 512 | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2882 | 20.563 | 20.513 |
| Right shift 1048576 B | 4,001,048,576 | 4,000,000,000 | 8,001,048,576 | 0.2857 | 20.603 | 20.541 |
| Right shift 256 B | 4,000,000,256 | 4,000,000,000 | 8,000,000,256 | 0.2930 | 20.575 | 20.514 |
| Right shift 4096 B | 4,000,004,096 | 4,000,000,000 | 8,000,004,096 | 0.2869 | 20.404 | 20.336 |
| Single cycle | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2967 | 20.419 | 20.371 |
| Skew swap | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2809 | 20.578 | 20.512 |
| Three blocks | 4,000,000,000 | 4,000,000,000 | 8,000,000,000 | 0.2842 | 20.568 | 20.507 |

<details>
<summary>Logical writes (bytes) and logical write rates (GB/s)</summary>

| Layout | Auto backing B | Auto scratch B | Auto total B | Copy total B | Auto GB/s | Copy GB/s |
| --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | 4,616,593,408 | 937,984 | 4,617,531,392 | 4,000,002,048 | 183.7 | 194.4 |
| Aligned 256 seed 20261226 | 4,588,122,112 | 8,065,024 | 4,596,187,136 | 4,000,002,048 | 188.8 | 194.5 |
| Aligned 256 seed 20261227 | 4,632,920,064 | 1,052,672 | 4,633,972,736 | 4,000,002,048 | 187.8 | 194.5 |
| Aligned 256 seed 512 | 4,553,433,088 | 958,464 | 4,554,391,552 | 4,000,002,048 | 180.6 | 194.3 |
| Capture-109 | 4,000,000,000 | 0 | 4,000,000,000 | 4,601,565,168 | 194.1 | 195.6 |
| Capture-254 | 4,000,000,000 | 0 | 4,000,000,000 | 4,673,076,528 | 192.7 | 194.0 |
| Capture-261 | 4,000,000,000 | 0 | 4,000,000,000 | 4,678,486,144 | 193.2 | 195.8 |
| Coprime rotation | 4,000,000,000 | 2,000,000,476 | 6,000,000,476 | 4,000,000,000 | 295.0 | 194.1 |
| Disjoint copy | 4,000,000,000 | 0 | 4,000,000,000 | 8,000,000,000 | 196.7 | 196.9 |
| Equal swap | 4,000,000,000 | 0 | 4,000,000,000 | 4,000,000,000 | 184.4 | 194.3 |
| Fibonacci swap | 4,487,836,300 | 689,696 | 4,488,525,996 | 4,000,000,000 | 160.1 | 194.5 |
| Gaps 64 | 4,000,000,000 | 0 | 4,000,000,000 | 4,055,626,112 | 166.3 | 194.7 |
| Left shift 1048576 B | 4,000,000,000 | 0 | 4,000,000,000 | 4,001,048,576 | 173.8 | 194.0 |
| Left shift 256 B | 4,000,000,000 | 1,048,576 | 4,001,048,576 | 4,000,000,256 | 187.7 | 195.6 |
| Left shift 4096 B | 4,000,000,000 | 1,048,576 | 4,001,048,576 | 4,000,004,096 | 186.1 | 196.2 |
| Near-equal swap | 4,000,000,004 | 2,000,000,004 | 6,000,000,008 | 4,000,000,004 | 294.7 | 194.8 |
| Random 1024 | 4,603,713,020 | 918,812 | 4,604,631,832 | 4,000,000,000 | 160.3 | 194.3 |
| Random 16 | 4,662,491,300 | 862,844 | 4,663,354,144 | 4,000,000,000 | 164.5 | 195.5 |
| Random 256 | 4,507,458,128 | 915,264 | 4,508,373,392 | 4,000,000,000 | 159.0 | 196.0 |
| Random 64 | 4,583,085,020 | 915,044 | 4,584,000,064 | 4,000,000,000 | 160.7 | 195.4 |
| Random 64 seed 20261226 | 4,592,113,088 | 914,920 | 4,593,028,008 | 4,000,000,000 | 159.3 | 194.3 |
| Random 64 seed 20261227 | 4,652,931,452 | 915,628 | 4,653,847,080 | 4,000,000,000 | 161.2 | 194.4 |
| Random 64 seed 512 | 4,704,416,692 | 911,256 | 4,705,327,948 | 4,000,000,000 | 160.7 | 194.5 |
| Right shift 1048576 B | 4,000,000,000 | 0 | 4,000,000,000 | 4,001,048,576 | 175.6 | 194.2 |
| Right shift 256 B | 4,000,000,000 | 1,048,576 | 4,001,048,576 | 4,000,000,256 | 187.9 | 194.4 |
| Right shift 4096 B | 4,000,000,000 | 1,048,576 | 4,001,048,576 | 4,000,004,096 | 186.7 | 196.0 |
| Single cycle | 4,000,000,000 | 1,048,572 | 4,001,048,572 | 4,000,000,000 | 190.1 | 195.9 |
| Skew swap | 4,000,000,000 | 1,048,572 | 4,001,048,572 | 4,000,000,000 | 190.0 | 194.4 |
| Three blocks | 4,000,000,000 | 363,636,240 | 4,363,636,240 | 4,000,000,000 | 210.3 | 194.5 |

</details>

<details>
<summary>Exec ranges and median GPU times (ms), Auto command counts and WA</summary>

| Layout | Auto Exec range | Copy Exec range | Auto GPU | Full GPU | Copy GPU | Auto copies | Auto dispatches | Auto WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | 24.407–25.457 | 20.563–20.613 | 24.592 | 41.015 | 20.522 | 0 | 13 | 1.154382 |
| Aligned 256 seed 20261226 | 24.267–24.695 | 20.558–20.590 | 24.271 | 40.871 | 20.505 | 0 | 19 | 1.149046 |
| Aligned 256 seed 20261227 | 24.642–24.972 | 20.563–20.579 | 24.541 | 41.057 | 20.513 | 0 | 10 | 1.158493 |
| Aligned 256 seed 512 | 24.226–25.368 | 20.579–20.686 | 24.182 | 41.044 | 20.529 | 0 | 10 | 1.138597 |
| Capture-109 | 20.568–20.918 | 23.502–23.825 | 20.499 | 43.882 | 23.456 | 0 | 144 | 1.000000 |
| Capture-254 | 20.748–20.908 | 23.968–24.672 | 20.698 | 45.397 | 24.033 | 0 | 74 | 1.000000 |
| Capture-261 | 20.697–21.303 | 23.861–24.098 | 20.648 | 44.497 | 23.833 | 0 | 61 | 1.000000 |
| Coprime rotation | 20.313–20.340 | 20.367–20.734 | 20.171 | 83.366 | 20.542 | 3 | 1912 | 1.500000 |
| Disjoint copy | 20.242–21.311 | 40.578–40.926 | 20.247 | 60.839 | 40.511 | 1 | 0 | 1.000000 |
| Equal swap | 21.567–22.078 | 20.585–20.660 | 21.559 | 40.981 | 20.539 | 0 | 1 | 1.000000 |
| Fibonacci swap | 27.977–28.393 | 20.549–21.101 | 27.895 | 82.680 | 20.504 | 0 | 7 | 1.122131 |
| Gaps 64 | 24.049–24.495 | 20.691–20.852 | 23.977 | 72.750 | 20.782 | 0 | 496 | 1.000000 |
| Left shift 1048576 B | 22.955–23.037 | 20.563–20.714 | 22.957 | 41.056 | 20.523 | 0 | 1 | 1.000000 |
| Left shift 256 B | 21.288–21.490 | 20.388–20.587 | 21.270 | 41.036 | 20.405 | 0 | 2 | 1.000262 |
| Left shift 4096 B | 21.448–21.663 | 20.380–20.609 | 21.378 | 41.032 | 20.341 | 0 | 2 | 1.000262 |
| Near-equal swap | 20.361–21.459 | 20.401–20.564 | 20.213 | 61.332 | 20.466 | 3 | 1907 | 1.500000 |
| Random 1024 | 28.705–28.723 | 20.579–20.595 | 28.623 | 76.639 | 20.514 | 0 | 10 | 1.151158 |
| Random 16 | 28.325–28.646 | 20.419–20.475 | 28.246 | 70.098 | 20.400 | 0 | 81 | 1.165839 |
| Random 256 | 28.048–29.550 | 20.402–20.411 | 27.953 | 76.000 | 20.357 | 0 | 10 | 1.127093 |
| Random 64 | 28.207–28.617 | 20.432–20.551 | 28.077 | 74.029 | 20.410 | 0 | 9 | 1.146000 |
| Random 64 seed 20261226 | 28.641–29.061 | 20.566–20.947 | 28.564 | 75.329 | 20.515 | 0 | 29 | 1.148257 |
| Random 64 seed 20261227 | 28.864–29.195 | 20.560–21.409 | 28.799 | 77.027 | 20.516 | 0 | 58 | 1.163462 |
| Random 64 seed 512 | 29.194–29.281 | 20.560–20.590 | 29.145 | 75.040 | 20.513 | 0 | 8 | 1.176332 |
| Right shift 1048576 B | 22.722–23.054 | 20.579–21.320 | 22.714 | 41.090 | 20.541 | 0 | 1 | 1.000000 |
| Right shift 256 B | 21.282–21.351 | 20.569–20.643 | 21.250 | 41.055 | 20.514 | 0 | 2 | 1.000262 |
| Right shift 4096 B | 21.421–21.440 | 20.343–20.558 | 21.376 | 41.048 | 20.336 | 0 | 2 | 1.000262 |
| Single cycle | 21.047–21.152 | 20.356–20.596 | 21.000 | 84.354 | 20.371 | 4 | 2 | 1.000262 |
| Skew swap | 21.053–21.063 | 20.560–20.612 | 21.004 | 84.056 | 20.512 | 4 | 2 | 1.000262 |
| Three blocks | 20.739–20.782 | 20.562–20.652 | 20.681 | 41.144 | 20.507 | 3 | 349 | 1.090909 |

</details>

<!-- copy:end -->

### Interpreting the 4 GB comparison

A separate [contiguous 4 GB transfer](vulkan/README.md#measure-automatic-selection) took 20.564 ms (median of six timed trials). Disjoint copy used one native command for 4 GB in Auto and two for 8 GB in Copy. The roughly twofold timing ratio tracks the byte ratio.

The three captures show a 12–14% Auto advantage in Exec. Auto writes 4 GB and Copy snapshots 4.602–4.678 GB. The corresponding times per GB are 5.15–5.19 ms for Auto and 5.11–5.16 ms for Copy. Their different byte counts explain the gap.

In an initial scaling pass, rounding every interval to 4 B changed the alignment of the packed snapshot offsets. Copy took 62.363, 24.817 and 59.423 ms for Capture-254, Capture-261 and Capture-109, respectively. Preserving the original offsets modulo 16 brought these times to 24.090, 23.898 and 23.523 ms. Both runs moved 4 GB per layout. The table uses the alignment-preserving inputs.

Near-equal swap and Coprime rotation both fill the backing. Auto writes about 2 GB of temporary data over the run, repeatedly reusing at most 1 MiB. Reuse in the 32 MiB L2 cache may help explain why Auto can slightly outperform Copy. The CUDA device attribute `CU_DEVICE_ATTRIBUTE_L2_CACHE_SIZE` reported 33,554,432 bytes. The timings do not establish cache hit rates.

A separate check compared the normal shader for chains of dependent transfers with the `no-chain` control, which issues individual native copies for the same layout. We used the same 1 MiB grant, WA cap of 2 and three timed trials after one warm-up, rotating the profiles. These are Exec medians in ms.

| Layout | Auto | Copy | No chain | Auto chain dispatches | No-chain copy commands |
| --- | --- | --- | --- | --- | --- |
| Near-equal swap | 20.383 | 20.587 | 81.900 | 1,907 | 5,724 |
| Coprime rotation | 20.311 | 20.567 | 89.221 | 1,912 | 5,736 |

Auto also issued three native copies in each case. Disabling the shader increased the submission count from two to six while preserving logical write volume. This control shows the cost of executing the relocation as thousands of copies. It does not isolate the reason for the smaller difference between Auto and a single whole-buffer copy.

### Original sizes before the 2 GiB cap

The following tables preserve the earlier `auto-full` measurements. The input sizes vary. They include the short-tail split and predate the 2 GiB region cap. The other suites starting at [Automatic recorder selection](#automatic-recorder-selection) also predate the short-tail optimization.

<details>
<summary>Original Auto, Full and Copy timings (ms) and copy sizes (bytes)</summary>

| Layout | Auto route | Auto Plan | Full Plan | Auto Exec | Full Exec | Copy Exec |
| --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | Reuse + Bands | 5.455 | 0.483 | **0.747** | 2.315 | 0.520 |
| Aligned 256 seed 20261226 | Reuse + Bands | 1.666 | 0.293 | **0.152** | 0.533 | 0.137 |
| Aligned 256 seed 20261227 | Reuse + Bands | 1.524 | 0.288 | **0.145** | 0.528 | 0.137 |
| Aligned 256 seed 512 | Reuse + Bands | 1.622 | 0.292 | **0.154** | 0.528 | 0.138 |
| Capture-109 | Reverse waves + Bands | 1.382 | 0.329 | **20.892** | 45.027 | 23.846 |
| Capture-254 | Reverse waves + Bands | 2.150 | 0.365 | **20.870** | 45.576 | 23.930 |
| Capture-261 | Reverse waves + Bands | 1.838 | 0.370 | **20.811** | 44.873 | 23.898 |
| Coprime rotation | Snapshot | 0.293 | 0.231 | **0.131** | 0.267 | 0.108 |
| Disjoint copy | Reverse waves | 0.236 | 0.233 | **0.112** | 0.301 | 0.212 |
| Equal swap | DAG | 0.429 | 0.228 | **0.740** | 1.397 | 0.707 |
| Fibonacci swap | Reuse | 0.357 | 0.293 | **0.745** | 1.626 | 0.526 |
| Gaps 64 | Reverse waves + Bands | 8.691 | 0.353 | 3.075 | **2.941** | 0.796 |
| Left shift 1048576 B | Reverse waves | 0.273 | 0.271 | **0.370** | 0.715 | 0.384 |
| Left shift 256 B | Reverse waves | 0.238 | 0.231 | **0.372** | 0.713 | 0.371 |
| Left shift 4096 B | Reverse waves | 0.241 | 0.229 | **0.368** | 0.715 | 0.377 |
| Near-equal swap | Snapshot | 0.346 | 0.232 | **0.762** | 2.089 | 0.710 |
| Random 1024 | Reuse + Bands | 26.312 | 0.613 | **16.915** | 44.136 | 11.462 |
| Random 16 | Reuse | 0.431 | 0.292 | **0.291** | 0.783 | 0.222 |
| Random 256 | Reuse + Bands | 4.281 | 0.375 | **4.212** | 10.804 | 2.759 |
| Random 64 | Reuse + Bands | 1.111 | 0.324 | **0.967** | 2.463 | 0.681 |
| Random 64 seed 20261226 | Reuse + Bands | 0.588 | 0.250 | **0.116** | 0.220 | 0.070 |
| Random 64 seed 20261227 | Snapshot | 0.459 | 0.244 | 0.210 | 0.210 | 0.069 |
| Random 64 seed 512 | Reuse + Bands | 0.579 | 0.251 | **0.115** | 0.213 | 0.069 |
| Right shift 1048576 B | Reverse waves | 0.276 | 0.274 | **0.359** | 0.722 | 0.389 |
| Right shift 256 B | Reverse waves | 0.251 | 0.236 | **0.275** | 0.709 | 0.377 |
| Right shift 4096 B | Reverse waves | 0.244 | 0.229 | **0.366** | 0.713 | 0.390 |
| Single cycle | Snapshot | 0.256 | 0.224 | **0.093** | 0.348 | 0.104 |
| Skew swap | Snapshot | 0.255 | 0.229 | **0.303** | 1.460 | 0.371 |
| Three blocks | Snapshot | 0.330 | 0.292 | **0.778** | 1.591 | 0.657 |

| Layout | Copy bytes | Moved bytes | Full bytes | Copy Plan | Copy Exec | Copy GPU |
| --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | 96,165,888 | 96,165,888 | 192,331,776 | 0.2913 | 0.520 | 0.475 |
| Aligned 256 seed 20261226 | 22,925,312 | 22,925,312 | 45,850,624 | 0.2224 | 0.137 | 0.093 |
| Aligned 256 seed 20261227 | 22,282,240 | 22,282,240 | 44,564,480 | 0.2175 | 0.137 | 0.091 |
| Aligned 256 seed 512 | 22,892,544 | 22,892,544 | 45,785,088 | 0.2142 | 0.138 | 0.093 |
| Capture-109 | 4,684,786,160 | 4,072,341,504 | 8,757,127,664 | 0.2807 | 23.846 | 23.567 |
| Capture-254 | 4,700,110,720 | 4,023,140,352 | 8,723,251,072 | 0.2879 | 23.930 | 23.854 |
| Capture-261 | 4,710,796,288 | 4,027,624,448 | 8,738,420,736 | 0.2926 | 23.898 | 23.828 |
| Coprime rotation | 16,777,212 | 16,777,212 | 33,554,424 | 0.2233 | 0.108 | 0.065 |
| Disjoint copy | 33,554,432 | 16,777,216 | 50,331,648 | 0.2305 | 0.212 | 0.161 |
| Equal swap | 134,217,728 | 134,217,728 | 268,435,456 | 0.2298 | 0.707 | 0.670 |
| Fibonacci swap | 96,631,268 | 96,631,268 | 193,262,536 | 0.2919 | 0.526 | 0.479 |
| Gaps 64 | 148,443,804 | 146,407,780 | 294,851,584 | 0.2936 | 0.796 | 0.740 |
| Left shift 1048576 B | 68,157,440 | 67,108,864 | 135,266,304 | 0.2706 | 0.384 | 0.340 |
| Left shift 256 B | 67,109,120 | 67,108,864 | 134,217,984 | 0.2275 | 0.371 | 0.330 |
| Left shift 4096 B | 67,112,960 | 67,108,864 | 134,221,824 | 0.2305 | 0.377 | 0.333 |
| Near-equal swap | 134,217,732 | 134,217,732 | 268,435,464 | 0.2328 | 0.710 | 0.672 |
| Random 1024 | 2,220,906,456 | 2,220,906,456 | 4,441,812,912 | 0.2878 | 11.462 | 11.393 |
| Random 16 | 36,833,928 | 36,833,928 | 73,667,856 | 0.2774 | 0.222 | 0.182 |
| Random 256 | 545,462,628 | 545,462,628 | 1,090,925,256 | 0.2877 | 2.759 | 2.711 |
| Random 64 | 126,967,976 | 126,967,976 | 253,935,952 | 0.2912 | 0.681 | 0.634 |
| Random 64 seed 20261226 | 5,814,388 | 5,814,388 | 11,628,776 | 0.2172 | 0.070 | 0.023 |
| Random 64 seed 20261227 | 5,650,576 | 5,650,576 | 11,301,152 | 0.2152 | 0.069 | 0.023 |
| Random 64 seed 512 | 5,617,308 | 5,617,308 | 11,234,616 | 0.2187 | 0.069 | 0.022 |
| Right shift 1048576 B | 68,157,440 | 67,108,864 | 135,266,304 | 0.2707 | 0.389 | 0.343 |
| Right shift 256 B | 67,109,120 | 67,108,864 | 134,217,984 | 0.2338 | 0.377 | 0.332 |
| Right shift 4096 B | 67,112,960 | 67,108,864 | 134,221,824 | 0.2281 | 0.390 | 0.333 |
| Single cycle | 16,777,216 | 16,777,216 | 33,554,432 | 0.2275 | 0.104 | 0.065 |
| Skew swap | 67,108,868 | 67,108,868 | 134,217,736 | 0.2299 | 0.371 | 0.332 |
| Three blocks | 123,033,016 | 123,033,016 | 246,066,032 | 0.2910 | 0.657 | 0.610 |

</details>

### When Auto finishes before Copy at the original sizes

Auto had a lower median Exec time than Copy on 11 of 29 layouts in this RTX run, down from 21 with unsplit copies.

- **Nine layouts moved fewer bytes than Copy.** These were the three captures, Disjoint copy and five shifts. Capture-254 moved 4,023,140,352 of 4,700,110,720 bytes. Of the 676,970,368 bytes outside the sources, 237,440,896 were gaps covered by neither sources nor destinations. The rest were destination-only bytes. For Right shift 256 B the difference in volume was just 256 B, too small to explain the timing difference on its own.
- **Two layouts moved every byte.** Single cycle took 0.093 ms versus 0.104 ms for Copy. Skew swap took 0.303 ms versus 0.371 ms. The three-trial comparison alone gives limited evidence for small differences.

### Skew swap with a separate tail

Skew swap exchanges adjacent blocks of 64 MiB and 4 B. The last word moves to the front and every other word shifts right by 4 B. There are no gaps. Auto writes all 67,108,868 bytes to the backing buffer and 1,048,324 bytes to external scratch.

In a separate 15-trial check (`--suite auto-full --layout 'Skew swap' --rounds 15`), Auto used four copy commands and two compute dispatches. Copy wrote to a separate buffer with one command containing two regions. Times below are in ms.

| Method | Median Exec | Exec range | Median GPU | GPU range |
| --- | --- | --- | --- | --- |
| Auto | 0.322 | 0.316–0.330 | 0.264 | 0.262–0.265 |
| Copy | 0.373 | 0.366–0.377 | 0.335 | 0.330–0.337 |
| Full | 1.458 | 1.455–1.477 | 1.419 | 1.416–1.436 |

The advantage persists in device timestamps. The in-place shift and the separate-buffer transfer have different access patterns. These timings do not isolate the hardware mechanism responsible for the difference.

### Effect of upload order

A separate RTX 5060 Ti experiment changed only the order of two uploads before each timed trial. We restored the input and uploaded an unrelated 128 MiB buffer using the same staging path. **Input last** uploads the unrelated buffer first. **Input first** uploads it after restoring the input. Neither upload is timed. We alternated orders over 32 trials per method after a warm-up, rotating the three methods and verifying the output after each execution. Each cell is a median in ms over 16 trials.

| Layout | Method | Exec, input last | Exec, input first | GPU, input last | GPU, input first |
| --- | --- | --- | --- | --- | --- |
| Right shift 16 B | Auto | 0.266 | 0.371 | 0.229 | 0.332 |
| Right shift 16 B | Copy | 0.370 | 0.370 | 0.333 | 0.332 |
| Right shift 16 B | Full | 0.702 | 0.704 | 0.664 | 0.667 |
| Skew swap | Auto | 0.302 | 0.399 | 0.264 | 0.361 |
| Skew swap | Copy | 0.373 | 0.371 | 0.334 | 0.333 |
| Skew swap | Full | 1.460 | 1.461 | 1.422 | 1.420 |

The right shift moves 64 MiB within one buffer by 16 B. Copy snapshots the full 64 MiB + 16 B extent. As a separate alignment check, copying exactly 64 MiB between distinct buffers took 0.364 ms with matching offsets and 0.367 ms with the destination advanced by 16 B.

Changing upload order removed Auto's advantage on the shift and reversed it on Skew swap. The GPU timestamps show the same effect. This is consistent with Auto benefiting from recently uploaded data in cache. The extra upload does not guarantee a cache flush, and we did not measure hardware cache counters.

### Upload order at 4 GiB

We repeated the upload-order test on the same RTX 5060 Ti with 4 GiB of data (4,294,967,296 bytes). Equal swap exchanges two 2 GiB halves. Skew swap exchanges a 4 GiB block with the 4 B word immediately after it. The shift moves 4 GiB right by 16 B. Copy and Full snapshot the entire extent, including the extra 4 B or 16 B where applicable. Auto has a 1 MiB scratch budget.

The two uploads are the input and an independent 128 MiB buffer. **Input last** restores the input immediately before timing. **Input first** uploads the independent buffer after restoring the input. Each result is the median of six timed trials in ms per order and method after one warm-up per method. All 117 runs passed the byte and guard checks. Plan includes command recording. Exec runs from submission to fence completion.

| Layout | Method | Plan, input last | Plan, input first | Exec, input last | Exec, input first | GPU, input last | GPU, input first |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Equal swap | Auto | 0.408 | 0.407 | 22.986 | 23.110 | 22.932 | 23.025 |
| Equal swap | Copy | 0.228 | 0.229 | 21.915 | 21.895 | 21.841 | 21.854 |
| Equal swap | Full | 0.227 | 0.232 | 43.813 | 44.213 | 43.703 | 44.063 |
| Skew swap | Auto | 0.256 | 0.257 | 22.552 | 22.612 | 22.492 | 22.560 |
| Skew swap | Copy | 0.231 | 0.227 | 21.837 | 21.886 | 21.784 | 21.821 |
| Skew swap | Full | 0.231 | 0.237 | 90.867 | 90.985 | 90.750 | 90.795 |
| Right shift 16 B | Auto | 0.237 | 0.238 | 22.310 | 22.392 | 22.268 | 22.340 |
| Right shift 16 B | Copy | 0.228 | 0.231 | 21.868 | 21.894 | 21.822 | 21.833 |
| Right shift 16 B | Full | 0.229 | 0.230 | 44.287 | 44.210 | 43.999 | 44.039 |

Skew swap Auto uses four native copy commands transferring 1,572,868 bytes including scratch traffic. Two compute dispatches save tile boundaries and move the remaining 4,294,180,864 bytes in place. The shift uses two compute dispatches. Equal swap uses the DAG shader. Copy uses one native copy command on each of these layouts.

Changing upload order increased Auto Exec by 0.3% for Skew swap and 0.4% for the shift. The much larger relative changes seen at 64 MiB did not persist at 4 GiB. These measurements do not establish a cache hit rate.

All three methods use the 2 GiB cap. Copy is faster than Auto on all three layouts for both upload orders. Full still has to write the shifted block to an offset of 4 B in Skew swap. Dividing its length into 2 GiB regions preserves that offset.

<details>
<summary>Before applying the 2 GiB region cap (ms)</summary>

| Layout | Method | Plan, input last | Plan, input first | Exec, input last | Exec, input first | GPU, input last | GPU, input first |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Equal swap | Auto | 0.421 | 0.412 | 23.043 | 23.108 | 22.920 | 23.052 |
| Equal swap | Copy | 0.231 | 0.231 | 62.874 | 62.854 | 62.757 | 62.757 |
| Equal swap | Full | 0.233 | 0.235 | 84.789 | 84.698 | 84.550 | 84.587 |
| Skew swap | Auto | 0.259 | 0.260 | 22.549 | 22.791 | 22.497 | 22.570 |
| Skew swap | Copy | 0.236 | 0.236 | 63.035 | 62.958 | 62.936 | 62.867 |
| Skew swap | Full | 0.240 | 0.237 | 126.053 | 125.945 | 125.978 | 125.847 |
| Right shift 16 B | Auto | 0.237 | 0.238 | 22.318 | 22.395 | 22.272 | 22.346 |
| Right shift 16 B | Copy | 0.227 | 0.229 | 62.900 | 62.930 | 62.799 | 62.820 |
| Right shift 16 B | Full | 0.231 | 0.236 | 125.924 | 125.832 | 125.667 | 125.711 |

</details>

#### A single copy region at the 4 GiB boundary

The earlier 63 ms Copy results depend on the size of a single region. In a separate test on NVIDIA 595.112.07, we kept one `vkCmdCopyBuffer` command and varied its region list. Both offsets were 128 B. We initialized the source once per size, took six timed samples after a warm-up per configuration and checked the full result after each group. All times are medians in ms.

| Total bytes | Regions | Exec | GPU |
| --- | --- | --- | --- |
| 4,000,000,000 | One | 20.570 | 20.432 |
| 4,294,967,280 (4 GiB − 16 B) | One | 22.126 | 22.009 |
| 4,294,967,296 (4 GiB) | One | 62.733 | 62.610 |
| 4,294,967,296 | 2 × 2 GiB | 21.942 | 21.877 |
| 4,294,967,296 | 4 × 1 GiB | 21.976 | 21.883 |
| 4,294,967,296 | 8 × 512 MiB | 22.008 | 21.884 |
| 4,294,967,312 (4 GiB + 16 B) | One | 62.756 | 62.630 |
| 4,294,967,312 | 4 × 1 GiB + 16 B | 22.002 | 21.864 |

The jump from 22.126 to 62.733 ms occurred over just 16 additional bytes. Splitting the region restored throughput with the same command count. The large gap between Auto and Copy above therefore depends on the baseline encoding. This test does not identify the internal driver mechanism. The recorder now caps every native copy region at 2 GiB. The one-region results above the cap are historical controls.

### Splitting the copy tail

On the RTX 5060 Ti (NVIDIA 595.112.07), we held both offsets at 128 B and varied the total length. For each length we compared one region with two ways of separating the final 4, 8 or 12 bytes from a multiple-of-16 prefix. **Regions** submits both regions in one `vkCmdCopyBuffer`. **Commands** records two calls in the same submission. Neither needs a barrier between the disjoint pieces. Both keep a single region when the length is divisible by 16.

| Bytes beyond 64 MiB | Unsplit Exec (ms) | Regions Exec (ms) | Commands Exec (ms) |
| --- | --- | --- | --- |
| 0 | 0.369 | 0.370 | 0.370 |
| 4 | 1.088 | 0.371 | 0.374 |
| 8 | 0.586 | 0.370 | 0.373 |
| 12 | 1.093 | 0.371 | 0.368 |
| 16 | 0.369 | 0.370 | 0.373 |

Each cell is the median of nine timed trials after one warm-up, rotating the order. The benchmark verifies all bytes after each copy. At +4 B the GPU timestamps also fell from 1.051 ms to 0.333 ms with Regions. Separating the tail recovered the aligned throughput without increasing the command count. This is consistent with the driver choosing a transfer width per region based on length, though the measurements cannot establish the actual instruction widths.

The main comparison uses **Regions** for every native buffer transfer in Auto, Copy and both phases of Full. The unsplit control is available as `copy-keep`. This separate sweep uses a shift fixture only to set the buffer size. The three copy profiles ignore the shift itself.

```sh
python3 vulkan/bench.py --binary build-vulkan/relocation_vk_bench --device 0 \
  --suite copy-tail --rounds 9 --output results/copy-tail
```

## Automatic recorder selection

The selection suite compares two ways of recording the same schedule. **Standard** keeps the original recorder. **Auto** can use Bands to combine independent operations. Both use the same incremental wave generator, a 1 MiB external grant and a WA limit of 2. Rows marked **+ Bands** used the cooperative recorder. Standard and Auto alternate over three timed repeats after a first run. Times are medians in milliseconds from planning through fence completion. Schedule is part of that total.

<!-- selection:start -->

<details>
<summary>NVIDIA GeForce RTX 5060 Ti — recorder selection</summary>

| Layout | Auto route | Standard ms | Auto ms | Auto schedule ms | Standard commands | Auto commands |
| --- | --- | --- | --- | --- | --- | --- |
| Equal swap | dag | 1.167 | 1.142 | 0.001 | 1 | 1 |
| Skew swap | snapshot | 0.552 | 0.553 | 0.011 | 6 | 6 |
| Near-equal swap | snapshot | 1.108 | 1.109 | 0.025 | 67 | 67 |
| Fibonacci swap | reuse | 1.091 | 1.105 | 0.026 | 36 | 36 |
| Three blocks | snapshot | 1.112 | 1.121 | 0.029 | 16 | 16 |
| Random 16 | reuse | 0.721 | 0.702 | 0.073 | 43 | 43 |
| Random 64 | reuse + Bands | 2.431 | 2.102 | 0.373 | 238 | 9 |
| Random 256 | reuse + Bands | 11.774 | 8.568 | 2.104 | 1,431 | 35 |
| Random 1024 | reuse + Bands | 58.815 | 41.649 | 16.203 | 6,478 | 7 |
| Gaps 64 | waves + Bands | 12.637 | 9.985 | 4.230 | 496 | 496 |
| Coprime rotation | snapshot | 0.367 | 0.351 | 0.011 | 11 | 11 |
| Disjoint copy | waves | 0.333 | 0.329 | 0.002 | 1 | 1 |
| Single cycle | snapshot | 0.329 | 0.329 | 0.007 | 6 | 6 |
| Right shift 256 B | waves | 0.514 | 0.510 | 0.004 | 2 | 2 |
| Left shift 256 B | waves | 0.615 | 0.623 | 0.004 | 2 | 2 |
| Right shift 4096 B | waves | 0.599 | 0.605 | 0.003 | 2 | 2 |
| Left shift 4096 B | waves | 0.612 | 0.612 | 0.004 | 2 | 2 |
| Right shift 1048576 B | waves | 0.615 | 0.631 | 0.004 | 1 | 1 |
| Left shift 1048576 B | waves | 0.627 | 0.641 | 0.004 | 1 | 1 |
| Random 64 seed 20261226 | reuse + Bands | 0.886 | 0.748 | 0.152 | 116 | 3 |
| Aligned 256 seed 20261226 | reuse + Bands | 2.892 | 1.907 | 0.718 | 505 | 7 |
| Random 64 seed 20261227 | snapshot | 0.654 | 0.660 | 0.112 | 65 | 65 |
| Aligned 256 seed 20261227 | reuse + Bands | 2.581 | 1.610 | 0.648 | 501 | 4 |
| Random 64 seed 512 | reuse + Bands | 0.847 | 0.709 | 0.140 | 119 | 3 |
| Aligned 256 seed 512 | reuse + Bands | 2.677 | 1.719 | 0.689 | 484 | 7 |
| Aligned 1024 | reuse + Bands | 12.033 | 6.280 | 2.879 | 1,999 | 18 |
| Capture-254 | waves + Bands | 32.552 | 23.029 | 0.607 | 360 | 74 |
| Capture-261 | waves + Bands | 23.628 | 22.660 | 0.481 | 189 | 61 |
| Capture-109 | waves + Bands | 22.298 | 22.370 | 0.347 | 255 | 144 |

</details>

<details>
<summary>Intel(R) Arc(tm) A770 Graphics (DG2) — recorder selection</summary>

| Layout | Auto route | Standard ms | Auto ms | Auto schedule ms | Standard commands | Auto commands |
| --- | --- | --- | --- | --- | --- | --- |
| Equal swap | dag | 1.547 | 1.546 | 0.001 | 1 | 1 |
| Skew swap | snapshot | 1.498 | 1.575 | 0.012 | 7 | 7 |
| Near-equal swap | snapshot | 3.772 | 3.770 | 0.022 | 69 | 69 |
| Fibonacci swap | reuse | 2.902 | 2.945 | 0.028 | 37 | 37 |
| Three blocks | snapshot | 2.615 | 2.825 | 0.025 | 17 | 17 |
| Random 16 | reuse | 1.728 | 1.793 | 0.078 | 59 | 59 |
| Random 64 | reuse + Bands | 6.007 | 4.133 | 0.362 | 306 | 9 |
| Random 256 | reuse + Bands | 29.922 | 16.828 | 2.153 | 1,704 | 35 |
| Random 1024 | reuse + Bands | 104.416 | 69.216 | 17.081 | 7,581 | 7 |
| Gaps 64 | waves + Bands | 65.381 | 17.118 | 4.281 | 9,033 | 496 |
| Coprime rotation | snapshot | 0.896 | 0.914 | 0.017 | 13 | 13 |
| Disjoint copy | waves | 0.670 | 0.782 | 0.004 | 1 | 1 |
| Single cycle | snapshot | 0.850 | 1.100 | 0.011 | 7 | 7 |
| Right shift 256 B | waves | 0.997 | 0.991 | 0.004 | 2 | 2 |
| Left shift 256 B | waves | 0.996 | 0.977 | 0.004 | 2 | 2 |
| Right shift 4096 B | waves | 2.132 | 2.056 | 0.004 | 2 | 2 |
| Left shift 4096 B | waves | 2.133 | 2.122 | 0.004 | 2 | 2 |
| Right shift 1048576 B | waves | 0.978 | 1.022 | 0.004 | 1 | 1 |
| Left shift 1048576 B | waves | 0.989 | 0.893 | 0.004 | 1 | 1 |
| Random 64 seed 20261226 | reuse + Bands | 2.035 | 0.995 | 0.133 | 185 | 3 |
| Aligned 256 seed 20261226 | reuse + Bands | 6.729 | 2.074 | 0.690 | 656 | 7 |
| Random 64 seed 20261227 | snapshot | 1.714 | 2.035 | 0.113 | 127 | 127 |
| Aligned 256 seed 20261227 | reuse + Bands | 6.570 | 1.879 | 0.664 | 672 | 4 |
| Random 64 seed 512 | reuse + Bands | 2.126 | 1.019 | 0.135 | 194 | 3 |
| Aligned 256 seed 512 | reuse + Bands | 6.801 | 2.060 | 0.707 | 625 | 7 |
| Aligned 1024 | reuse + Bands | 29.372 | 9.119 | 4.762 | 2,244 | 18 |
| Capture-254 | waves + Bands | 71.050 | 47.144 | 0.591 | 3,132 | 74 |
| Capture-261 | waves + Bands | 58.225 | 39.395 | 0.512 | 2,321 | 61 |
| Capture-109 | waves + Bands | 51.227 | 31.174 | 0.320 | 1,802 | 144 |

</details>

<!-- selection:end -->

## Submission limits and reverse waves

The recorder splits each batch into submissions of at most 1,024 movement commands and waits for each fence before the next submit. GPU time sums the timestamp intervals of the submissions. Total time includes the intervening waits. The planner still checks a conservative 16,384-command bound. Reverse waves have no independent wave-count ceiling.

The table below records the standard recorder before automatic Bands selection. It shows why the number of submissions can differ across devices even for the same waves.

| Main suite, Auto | RTX commands | RTX submits | Arc commands | Arc submits |
| --- | ---: | ---: | ---: | ---: |
| Gaps 64 | 496 | 1 | 9,033 | 9 |
| Random 256 | 1,431 | 2 | 1,704 | 2 |
| Aligned 1024 | 1,999 | 2 | 2,244 | 3 |

## Vector transfers

The [recorder](vulkan/README.md#vector-transfers) now combines four adjacent words when the addresses, dependency order and available parallelism permit it. The table shows **GPU time in ms** before and after this change. Both versions include the dedicated reverse wave shader. Each entry is a median of three warm runs. The grant is 1 MiB except where marked zero. All corresponding write counts and movement command counts matched.

| Layout | Recorder | RTX 5060 Ti | Arc A770 |
| --- | --- | ---: | ---: |
| Equal swap | Auto | 0.888 → 0.696 | 3.583 → 1.033 |
| Equal swap | Rotate | 0.670 → 0.670 | 1.075 → 0.695 |
| Equal swap | Bands | 0.685 → 0.682 | 2.441 → 0.745 |
| Aligned 1024 | Bands | 0.753 → 0.678 | 3.039 → 1.192 |
| Aligned 1024 | Uniform | 1.274 → 1.216 | 3.336 → 1.563 |
| Right shift 256 B | Auto | 0.249 → 0.231 | 1.061 → 0.491 |
| Left shift 256 B | Auto | 0.346 → 0.333 | 1.061 → 0.490 |
| Right shift 256 B, zero | Bands | 16.783 → 8.473 | 80.870 → 23.062 |
| Left shift 256 B, zero | Bands | 20.427 → 9.400 | 80.805 → 22.980 |
| Left shift 1 MiB | Auto | 0.323 → 0.317 | 0.670 → 0.383 |

Vectorizing every untiled shift reduced the number of independent lanes too far on RTX. For a 4 KiB right shift without scratch, GPU time increased from 3.799 to 4.410 ms in a five-repeat test. The recorder keeps scalar residue chains on RTX. On Intel Mesa it enables vector residue chains for wide shifts. A separate five-repeat Bands check on Fibonacci swap showed little change (0.679 → 0.682 ms on RTX and 2.219 → 2.223 ms on Arc). Its workgroup count stayed at 62,165.

These vector comparisons predate automatic recorder selection. The figures here preserve the original experiment.

## Environment and protocol

- NVIDIA GeForce RTX 5060 Ti, NVIDIA driver 595.112.07, Vulkan 1.4.329, 64-bit timestamps.
- Intel Arc A770 (DG2), ANV Mesa 26.2.4-1ubuntu1~26.04.1, Vulkan 1.4.354, 36-bit timestamps.
- AMD Ryzen 9 7950X, x86-64 Linux, and glibc 2.43. The benchmark process was pinned to one host CPU. The sample was built with CMake Release (`-O3 -DNDEBUG`) and Vulkan 1.2 shaders compiled with `glslc --target-env=vulkan1.2 -O`.
- Each device/layout pair starts a fresh process in the main and ablation suites. The driver shuffles the initial method order with a fixed seed per layout and rotates that order each round. Each profile has one first observation and three repeated observations. The first observation is the first for that profile in its process. Profiles can share Vulkan pipeline and driver caches. Tables show the independent medians and observed minima and maxima. A sum of component medians can differ from the median total. The scratch and WA controls use the same seeded order and a fresh process per profile to contain per-profile device failures.
- Input generation, backing and scratch allocations, data restoration, and the independent whole-backing reference and verification all sit outside the timing interval. The harness compares every word in every backing, including holes and guards, after each measurement. External Vulkan validation layers were disabled. The normal command-bound and write-budget checks are enabled.

## Timing and traffic definitions

**Plan** covers validation and compressed reduction. **Schedule** covers selecting and lowering a DAG partition, waves, or ordered program. **Record** covers recording the Vulkan command buffer, including encoding GPU metadata and obtaining pipelines as needed. The Full and Rotate controls have no compressed plan or schedule. Their recording times include control-specific setup from the original moves. **GPU** is the device timestamp interval around the movement commands and their barriers. **Total** starts just before planning, or before recording for Full and Rotate, and ends when the completion fence returns. Total includes queue submission and waiting.

**Moved bytes** are the nonidentity destination volume. **Managed writes** count writes into backings, including provisional reuse writes. **Scratch writes** count bytes saved across the entire operation, while **peak scratch** measures the largest live external scratch extent reported by the schedule. Managed WA divides managed writes by moved bytes. Total WA divides managed writes plus external scratch writes by moved bytes. Both WA measures exclude writes to workgroup shared memory. These are logical payload counters. Actual DRAM or PCIe traffic depends on the driver, caches, and hardware.

**Logical transfers** count the program copies and wave operations plus the per-word cursor writes, including its scratch saves. Full counts copies into the snapshot and from it into destinations. Rotate reports word transfers. **Movement commands** count recorded `vkCmdCopyBuffer` calls and dispatches. A copy command can contain many regions. The barrier count covers the recorded movement synchronization. The command bound is the planner's conservative bound. The two stand-alone comparison controls report zero for that field because they have no compressed schedule.

## Inputs and policies

For the paper-scale synthetic layouts, every source, destination, and length in the CPU fixture is multiplied by four to preserve the geometry at the Vulkan sample's word granularity. Coprime rotation uses adjacent blocks of 2²¹ and 2²¹ − 1 words to preserve the published adjacent-block geometry and its single long cycle. The smaller Near-equal swap control has adjacent blocks of 32,768 and 32,769 words. Other generated layouts cover opposite directions and three displacements for a 64 MiB overlapping shift, single-cycle rotation and independent aligned or word-aligned permutations. Outside the 4 GB suite, the capture rows use the archived byte ranges with buffer IDs compacted. Each backing extends to its largest source or destination endpoint. Independent guards are outside these extents.

- **Auto** selects a schedule at the stated grant and write limit and can record it with Bands. The default grant is 1,048,576 bytes and the total WA cap is 2.000. **DAG** controls for schedule selection at the same grant and cap. It includes private-word cycles and eligible boundary staging. The zero-grant Auto profiles also show execution without external scratch.
- **Full** freezes all declared backing bytes, including holes. It then copies each destination from the frozen source view. Its grant equals the sum of backing extents. The table omits a WA cap for this method. Even a source-only gap or unaffected range may contribute bytes to the snapshot.
- **Snapshot**, **Reuse**, and **waves** request the corresponding schedule families at the same grant and cap. Reuse may select one-stage Snapshot. The result reports the actual route. When a bounded wave trial fails, Auto can still find a snapshot or reuse program. The reason records which resource limit stopped exploration. An ineligible or rejected forced family can return a reason and execute the cursor.
- **Rotate** specializes a single adjacent two-block exchange with the Vulformer tiled rotation shader, using at most the listed scratch grant. Its initial record includes rotation-specific pipeline setup.
- **Ablations** change one selection or lowering constraint. `fixed` uses checkpoints at fixed thresholds of 32 KiB, 256 KiB, and 4 MiB when they fit the layout. `no-chain` removes the ordered chain dispatch. `no-block` disables Repeat blocking and widening. `no-boundary` disables boundary scratch for overlapping moves. `logical-limit` tests the 16,384 limit against logical calls instead of physical movement commands. An ablation can change the selected route. For inputs where it changes nothing, the measured spread shows timing variability under identical lowering.

## Results

The main table uses fresh RTX Auto and Full measurements from the paired suite. Arc Auto comes from the selection suite. Arc Full and the remaining comparison profiles retain their earlier measurements. In the older controls, ablations, cooperative, hybrid and Vulformer tables, Auto denotes the standard recorder before automatic Bands selection.

The summary shows median **total** time and Auto total write amplification. Expand the tables for command counts, selected paths, timing components, and variability. `—` indicates an unavailable value. The capture Full rows can need over 4 GiB of additional device memory.

<!-- measurements:start -->

| GPU | Layout | Auto route | Auto (ms) | DAG (ms) | Full (ms) | Auto WA |
| --- | --- | --- | --- | --- | --- | --- |
| RTX 5060 Ti | Equal swap | dag | 1.142 | 1.149 | 1.629 | 1.000000 |
| RTX 5060 Ti | Fibonacci swap | reuse | 1.107 | 49.007 | 3.347 | 1.634295 |
| RTX 5060 Ti | Coprime rotation | snapshot | 0.369 | 2.037 | 0.751 | 1.500000 |
| RTX 5060 Ti | Random 1024 | reuse + Bands | 42.799 | 6,077.818 | 50.606 | 1.230958 |
| RTX 5060 Ti | Capture-254 | waves + Bands | 23.022 | 7,302.630 | 45.939 | 1.000000 |
| RTX 5060 Ti | Capture-261 | waves + Bands | 22.672 | 4,502.614 | 44.931 | 1.000000 |
| RTX 5060 Ti | Capture-109 | waves + Bands | 22.277 | 2,559.272 | 45.365 | 1.000000 |
| Arc A770 | Equal swap | dag | 1.546 | 1.676 | 4.079 | 1.000000 |
| Arc A770 | Fibonacci swap | reuse | 2.945 | 54.447 | 2.096 | 1.634295 |
| Arc A770 | Coprime rotation | snapshot | 0.914 | 5.056 | 1.174 | 1.500000 |
| Arc A770 | Random 1024 | reuse + Bands | 69.216 | 1,192.576 | 77.597 | 1.230958 |
| Arc A770 | Capture-254 | waves + Bands | 47.144 | 7,819.839 | 56.339 | 1.000000 |
| Arc A770 | Capture-261 | waves + Bands | 39.395 | 5,325.601 | 55.455 | 1.000000 |
| Arc A770 | Capture-109 | waves + Bands | 31.174 | 2,936.522 | 57.738 | 1.000000 |

### Recorded toolchain

| Field | Value |
| --- | --- |
| System | Linux-7.0.0-56-generic-x86_64-with-glibc2.43 |
| C++ | g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0 |
| Shader compiler | shaderc 2026.1-1 |
| Capture archive SHA-256 | 8394a23055681db92a79f0b3fbaea5ff8689ed468b39e16f26484ceadfb50736 |

### Main comparison

<details>
<summary>RTX 5060 Ti timings (ms)</summary>

| Layout | Profile / grant / WA limit | Route | Trials | Plan med. | Schedule med. | Record med. | GPU first | GPU med. | GPU min–max | Total first | Total med. | Total min–max |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.360 | 2.861 | 2.268 | 0.686 | 0.682 | 0.676–0.689 | 122.965 | 6.414 | 6.220–6.494 |
| Aligned 1024 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.606 | 0.206 | 1.317 | 11.699 | 11.730 | 11.713–11.734 | 127.548 | 13.911 | 13.105–14.337 |
| Aligned 1024 | Full / 96,165,888 B | full | 3 | 0.000 | 0.000 | 0.475 | 2.262 | 2.268 | 2.265–2.273 | 2.865 | 2.790 | 2.784–2.796 |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.100 | 0.705 | 0.833 | 0.094 | 0.095 | 0.085–0.095 | 88.003 | 1.783 | 1.729–1.795 |
| Aligned 256 seed 20261226 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.086 | 0.041 | 0.428 | 2.398 | 2.414 | 2.404–2.420 | 112.268 | 3.028 | 3.005–3.094 |
| Aligned 256 seed 20261226 | Full / 22,925,312 B | full | 3 | 0.000 | 0.000 | 0.282 | 0.492 | 0.481 | 0.479–0.482 | 0.818 | 0.806 | 0.804–0.811 |
| Aligned 256 seed 20261227 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.093 | 0.687 | 0.748 | 0.077 | 0.085 | 0.077–0.086 | 59.786 | 1.666 | 1.611–1.715 |
| Aligned 256 seed 20261227 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.087 | 0.040 | 0.443 | 2.275 | 2.284 | 2.283–2.285 | 104.895 | 2.913 | 2.887–2.931 |
| Aligned 256 seed 20261227 | Full / 22,282,240 B | full | 3 | 0.000 | 0.000 | 0.285 | 0.480 | 0.475 | 0.473–0.478 | 0.815 | 0.808 | 0.792–0.812 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.104 | 0.727 | 0.816 | 0.094 | 0.086 | 0.083–0.094 | 59.247 | 1.783 | 1.731–1.794 |
| Aligned 256 seed 512 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.088 | 0.044 | 0.430 | 2.358 | 2.366 | 2.354–2.371 | 104.690 | 2.985 | 2.958–3.022 |
| Aligned 256 seed 512 | Full / 22,892,544 B | full | 3 | 0.000 | 0.000 | 0.280 | 0.475 | 0.475 | 0.472–0.476 | 0.866 | 0.800 | 0.791–0.800 |
| Capture-109 | auto / 1,048,576 B / 2.000 | waves + Bands | 3 | 0.183 | 0.336 | 0.864 | 20.835 | 20.820 | 20.819–20.845 | 82.080 | 22.277 | 22.271–22.455 |
| Capture-109 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.173 | 0.288 | 0.741 | 2,557.136 | 2,557.831 | 2,557.657–2,557.936 | 2,668.583 | 2,559.272 | 2,559.128–2,559.977 |
| Capture-109 | Full / 4,684,786,160 B | full | 3 | 0.000 | 0.000 | 0.334 | 44.536 | 44.946 | 44.709–44.976 | 44.943 | 45.365 | 45.148–45.399 |
| Capture-254 | auto / 1,048,576 B / 2.000 | waves + Bands | 3 | 0.334 | 0.596 | 1.223 | 20.798 | 20.807 | 20.790–20.825 | 49.684 | 23.022 | 23.019–23.053 |
| Capture-254 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.325 | 0.446 | 2.131 | 7,301.041 | 7,299.178 | 7,298.690–7,300.192 | 7,414.709 | 7,302.630 | 7,302.420–7,303.231 |
| Capture-254 | Full / 4,700,110,720 B | full | 3 | 0.000 | 0.000 | 0.371 | 45.470 | 45.453 | 45.428–45.583 | 46.134 | 45.939 | 45.874–46.022 |
| Capture-261 | auto / 1,048,576 B / 2.000 | waves + Bands | 3 | 0.339 | 0.464 | 1.024 | 20.778 | 20.782 | 20.735–20.784 | 78.961 | 22.672 | 22.632–22.685 |
| Capture-261 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.349 | 0.453 | 2.067 | 4,500.246 | 4,499.436 | 4,498.061–4,499.739 | 4,606.608 | 4,502.614 | 4,501.378–4,503.105 |
| Capture-261 | Full / 4,710,796,288 B | full | 3 | 0.000 | 0.000 | 0.364 | 44.586 | 44.492 | 44.312–44.786 | 45.082 | 44.931 | 44.756–45.227 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.006 | 0.016 | 0.230 | 0.078 | 0.078 | 0.078–0.078 | 16.974 | 0.369 | 0.355–0.376 |
| Coprime rotation | dag / 1,048,576 B / 2.000 | dag | 3 | 0.003 | 0.001 | 0.348 | 1.631 | 1.639 | 1.634–1.641 | 102.675 | 2.037 | 2.030–2.042 |
| Coprime rotation | Full / 16,777,212 B | full | 3 | 0.000 | 0.000 | 0.222 | 0.497 | 0.488 | 0.488–0.494 | 0.796 | 0.751 | 0.747–0.752 |
| Coprime rotation | rotate / 1,048,576 B / 2.000 | rotate | 3 | 0.000 | 0.000 | 0.236 | 0.038 | 0.038 | 0.037–0.038 | 28.203 | 0.309 | 0.307–0.318 |
| Coprime rotation | snapshot / 1,048,576 B / 2.000 | snapshot | 3 | 0.004 | 0.009 | 0.232 | 0.080 | 0.080 | 0.079–0.080 | 16.864 | 0.368 | 0.367–0.368 |
| Coprime rotation | reuse / 1,048,576 B / 2.000 | reuse | 3 | 0.006 | 0.016 | 0.247 | 0.100 | 0.098 | 0.098–0.099 | 29.388 | 0.405 | 0.405–0.439 |
| Disjoint copy | auto / 1,048,576 B / 2.000 | waves | 3 | 0.006 | 0.003 | 0.218 | 0.063 | 0.062 | 0.062–0.064 | 0.388 | 0.326 | 0.325–0.336 |
| Disjoint copy | dag / 1,048,576 B / 2.000 | dag | 3 | 0.004 | 0.001 | 0.360 | 0.490 | 0.497 | 0.497–0.497 | 110.434 | 0.905 | 0.904–0.914 |
| Disjoint copy | Full / 33,554,432 B | full | 3 | 0.000 | 0.000 | 0.226 | 0.238 | 0.240 | 0.239–0.242 | 0.502 | 0.503 | 0.499–0.509 |
| Disjoint copy | waves / 1,048,576 B / 2.000 | waves | 3 | 0.006 | 0.003 | 0.216 | 0.063 | 0.063 | 0.061–0.064 | 0.360 | 0.324 | 0.232–0.331 |
| Equal swap | auto / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.001 | 0.393 | 0.687 | 0.696 | 0.694–0.697 | 28.147 | 1.142 | 1.141–1.179 |
| Equal swap | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.001 | 0.391 | 0.697 | 0.698 | 0.687–0.698 | 1.138 | 1.149 | 1.131–1.156 |
| Equal swap | Full / 134,217,728 B | full | 3 | 0.000 | 0.000 | 0.233 | 1.360 | 1.360 | 1.358–1.361 | 1.630 | 1.629 | 1.627–1.713 |
| Equal swap | rotate / 1,048,576 B / 2.000 | rotate | 3 | 0.000 | 0.000 | 0.253 | 0.666 | 0.670 | 0.669–0.696 | 34.887 | 0.966 | 0.941–0.996 |
| Equal swap | snapshot / 1,048,576 B / 2.000 | snapshot | 3 | 0.007 | 0.011 | 0.322 | 0.659 | 0.660 | 0.658–0.661 | 1.050 | 1.045 | 1.024–1.213 |
| Equal swap | reuse / 1,048,576 B / 2.000 | snapshot | 3 | 0.007 | 0.013 | 0.314 | 0.657 | 0.661 | 0.660–0.663 | 27.016 | 1.037 | 1.035–1.038 |
| Fibonacci swap | auto / 1,048,576 B / 2.000 | reuse | 3 | 0.011 | 0.028 | 0.319 | 0.697 | 0.698 | 0.698–0.700 | 17.719 | 1.107 | 1.095–1.111 |
| Fibonacci swap | dag / 1,048,576 B / 2.000 | dag | 3 | 0.011 | 0.004 | 0.457 | 48.311 | 48.344 | 48.328–48.401 | 149.520 | 49.007 | 48.927–49.265 |
| Fibonacci swap | Full / 96,631,268 B | full | 3 | 0.000 | 0.000 | 0.294 | 3.007 | 3.007 | 3.007–3.009 | 3.352 | 3.347 | 3.345–3.349 |
| Fibonacci swap | rotate / 1,048,576 B / 2.000 | rotate | 3 | 0.000 | 0.000 | 0.324 | 27.700 | 27.692 | 27.686–27.724 | 55.911 | 28.083 | 28.081–28.517 |
| Fibonacci swap | snapshot / 1,048,576 B / 2.000 | snapshot | 3 | 0.011 | 0.020 | 0.296 | 0.576 | 0.573 | 0.571–0.575 | 17.498 | 0.942 | 0.858–0.952 |
| Fibonacci swap | reuse / 1,048,576 B / 2.000 | reuse | 3 | 0.011 | 0.029 | 0.357 | 0.698 | 0.697 | 0.696–0.698 | 1.106 | 1.139 | 1.114–1.148 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | waves + Bands | 3 | 0.150 | 4.232 | 2.496 | 3.037 | 3.040 | 3.035–3.050 | 37.970 | 9.989 | 9.983–10.136 |
| Gaps 64 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.150 | 0.224 | 0.694 | 108.267 | 108.304 | 108.274–108.312 | 222.458 | 109.455 | 109.448–109.623 |
| Gaps 64 | Full / 148,443,804 B | full | 3 | 0.000 | 0.000 | 0.317 | 4.409 | 4.403 | 4.400–4.408 | 4.813 | 4.781 | 4.764–4.784 |
| Gaps 64 | waves / 1,048,576 B / 2.000 | waves | 3 | 0.148 | 6.440 | 1.791 | 6.398 | 6.423 | 6.416–6.433 | 15.150 | 14.887 | 14.836–15.324 |
| Left shift 1048576 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.003 | 0.245 | 0.316 | 0.323 | 0.322–0.324 | 38.334 | 0.623 | 0.623–0.625 |
| Left shift 1048576 B | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.001 | 0.422 | 3.419 | 3.413 | 3.407–3.423 | 122.281 | 3.889 | 3.883–3.904 |
| Left shift 1048576 B | Full / 68,157,440 B | full | 3 | 0.000 | 0.000 | 0.251 | 0.666 | 0.675 | 0.675–0.677 | 0.972 | 0.973 | 0.972–0.973 |
| Left shift 256 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.003 | 0.228 | 0.330 | 0.333 | 0.331–0.333 | 40.440 | 0.610 | 0.608–0.638 |
| Left shift 256 B | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.002 | 0.409 | 2.977 | 2.991 | 2.976–2.998 | 111.291 | 3.460 | 3.425–3.462 |
| Left shift 256 B | Full / 67,109,120 B | full | 3 | 0.000 | 0.000 | 0.242 | 0.671 | 0.672 | 0.667–0.673 | 0.942 | 0.945 | 0.936–0.962 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.011 | 0.004 | 0.234 | 0.324 | 0.327 | 0.325–0.329 | 39.031 | 0.615 | 0.613–0.636 |
| Left shift 4096 B | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.002 | 0.401 | 3.002 | 3.002 | 3.000–3.008 | 104.645 | 3.461 | 3.448–3.496 |
| Left shift 4096 B | Full / 67,112,960 B | full | 3 | 0.000 | 0.000 | 0.238 | 0.674 | 0.671 | 0.671–0.673 | 0.954 | 0.950 | 0.947–0.954 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.008 | 0.026 | 0.317 | 0.719 | 0.717 | 0.716–0.719 | 19.021 | 1.219 | 1.107–1.245 |
| Near-equal swap | dag / 1,048,576 B / 2.000 | dag | 3 | 0.008 | 0.002 | 0.395 | 26.645 | 26.628 | 26.626–26.653 | 128.568 | 27.124 | 27.073–27.476 |
| Near-equal swap | Full / 134,217,732 B | full | 3 | 0.000 | 0.000 | 0.232 | 4.174 | 4.180 | 4.176–4.182 | 4.455 | 4.459 | 4.455–4.464 |
| Near-equal swap | rotate / 1,048,576 B / 2.000 | rotate | 3 | 0.000 | 0.000 | 0.240 | 0.708 | 0.712 | 0.711–0.712 | 36.890 | 0.993 | 0.987–0.999 |
| Random 1024 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 1.128 | 15.954 | 7.712 | 16.819 | 16.806 | 16.806–16.825 | 104.362 | 42.799 | 41.503–42.835 |
| Random 1024 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.982 | 1.848 | 4.351 | 6,043.779 | 6,072.266 | 6,060.321–6,079.366 | 6,150.983 | 6,077.818 | 6,067.908–6,086.937 |
| Random 1024 | Full / 2,220,906,456 B | full | 3 | 0.000 | 0.000 | 0.584 | 49.406 | 49.963 | 49.686–49.965 | 50.265 | 50.606 | 50.356–50.626 |
| Random 16 | auto / 1,048,576 B / 2.000 | reuse | 3 | 0.025 | 0.076 | 0.330 | 0.242 | 0.239 | 0.238–0.239 | 17.508 | 0.717 | 0.715–0.722 |
| Random 16 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.020 | 0.018 | 0.472 | 17.633 | 17.622 | 17.614–17.623 | 119.970 | 18.197 | 18.148–18.206 |
| Random 16 | Full / 36,833,928 B | full | 3 | 0.000 | 0.000 | 0.288 | 0.849 | 0.847 | 0.846–0.849 | 1.206 | 1.183 | 1.178–1.184 |
| Random 16 | snapshot / 1,048,576 B / 2.000 | snapshot | 3 | 0.025 | 0.065 | 0.356 | 0.388 | 0.382 | 0.381–0.386 | 18.031 | 0.878 | 0.878–0.890 |
| Random 16 | reuse / 1,048,576 B / 2.000 | reuse | 3 | 0.024 | 0.083 | 0.320 | 0.233 | 0.233 | 0.232–0.239 | 0.728 | 0.808 | 0.717–0.877 |
| Random 256 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.219 | 2.084 | 1.972 | 4.148 | 4.163 | 4.160–4.170 | 67.708 | 8.559 | 8.508–8.627 |
| Random 256 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.213 | 0.492 | 0.874 | 416.858 | 416.403 | 416.098–416.821 | 534.302 | 418.375 | 417.697–418.555 |
| Random 256 | Full / 545,462,628 B | full | 3 | 0.000 | 0.000 | 0.364 | 16.497 | 16.503 | 16.497–16.511 | 16.991 | 16.913 | 16.909–16.959 |
| Random 64 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.073 | 0.390 | 0.730 | 0.910 | 0.917 | 0.908–0.926 | 60.354 | 2.232 | 2.151–2.472 |
| Random 64 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.059 | 0.080 | 0.589 | 74.419 | 74.342 | 74.311–74.434 | 184.613 | 75.171 | 75.164–75.323 |
| Random 64 | Full / 126,967,976 B | full | 3 | 0.000 | 0.000 | 0.318 | 2.815 | 2.807 | 2.806–2.815 | 3.212 | 3.188 | 3.176–3.232 |
| Random 64 seed 20261226 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.052 | 0.149 | 0.407 | 0.059 | 0.059 | 0.058–0.060 | 58.011 | 0.726 | 0.694–0.757 |
| Random 64 seed 20261226 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.037 | 0.048 | 0.397 | 1.914 | 1.917 | 1.913–1.921 | 104.065 | 2.457 | 2.407–2.470 |
| Random 64 seed 20261226 | Full / 5,814,388 B | full | 3 | 0.000 | 0.000 | 0.241 | 0.188 | 0.183 | 0.182–0.184 | 0.510 | 0.467 | 0.467–0.474 |
| Random 64 seed 20261227 | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.047 | 0.130 | 0.303 | 0.170 | 0.165 | 0.164–0.166 | 17.693 | 0.698 | 0.679–0.702 |
| Random 64 seed 20261227 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.038 | 0.047 | 0.374 | 1.853 | 1.864 | 1.863–1.869 | 103.804 | 2.365 | 2.364–2.404 |
| Random 64 seed 20261227 | Full / 5,650,576 B | full | 3 | 0.000 | 0.000 | 0.232 | 0.109 | 0.111 | 0.110–0.111 | 0.419 | 0.386 | 0.382–0.403 |
| Random 64 seed 512 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.047 | 0.156 | 0.409 | 0.057 | 0.058 | 0.058–0.067 | 58.166 | 0.727 | 0.724–0.804 |
| Random 64 seed 512 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.033 | 0.050 | 0.378 | 1.850 | 1.861 | 1.853–1.863 | 103.614 | 2.390 | 2.361–2.391 |
| Random 64 seed 512 | Full / 5,617,308 B | full | 3 | 0.000 | 0.000 | 0.238 | 0.180 | 0.178 | 0.177–0.178 | 0.511 | 0.459 | 0.459–0.468 |
| Right shift 1048576 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.248 | 0.304 | 0.305 | 0.303–0.307 | 39.025 | 0.611 | 0.610–0.613 |
| Right shift 1048576 B | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.001 | 0.434 | 3.775 | 3.786 | 3.781–3.801 | 113.140 | 4.284 | 4.250–4.303 |
| Right shift 1048576 B | Full / 68,157,440 B | full | 3 | 0.000 | 0.000 | 0.248 | 0.671 | 0.678 | 0.678–0.679 | 0.984 | 0.974 | 0.967–0.977 |
| Right shift 256 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.229 | 0.232 | 0.234 | 0.233–0.235 | 39.504 | 0.511 | 0.510–0.518 |
| Right shift 256 B | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.002 | 0.402 | 3.591 | 3.601 | 3.597–3.602 | 121.987 | 4.060 | 4.042–4.110 |
| Right shift 256 B | Full / 67,109,120 B | full | 3 | 0.000 | 0.000 | 0.232 | 0.663 | 0.672 | 0.670–0.673 | 0.939 | 0.943 | 0.937–0.956 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.246 | 0.319 | 0.321 | 0.320–0.322 | 38.391 | 0.742 | 0.608–0.813 |
| Right shift 4096 B | dag / 1,048,576 B / 2.000 | dag | 3 | 0.008 | 0.002 | 0.384 | 3.591 | 3.593 | 3.585–3.601 | 114.682 | 4.033 | 4.033–4.039 |
| Right shift 4096 B | Full / 67,112,960 B | full | 3 | 0.000 | 0.000 | 0.235 | 0.674 | 0.673 | 0.672–0.681 | 0.943 | 0.950 | 0.945–0.950 |
| Right shift 4096 B | waves / 1,048,576 B / 2.000 | waves | 3 | 0.008 | 0.003 | 0.223 | 0.323 | 0.324 | 0.323–0.324 | 0.597 | 0.595 | 0.593–0.598 |
| Single cycle | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.006 | 0.010 | 0.222 | 0.053 | 0.053 | 0.052–0.053 | 38.206 | 0.326 | 0.325–0.340 |
| Single cycle | dag / 1,048,576 B / 2.000 | dag | 3 | 0.004 | 0.002 | 0.346 | 0.670 | 0.677 | 0.675–0.677 | 110.184 | 1.069 | 1.069–1.073 |
| Single cycle | Full / 16,777,216 B | full | 3 | 0.000 | 0.000 | 0.223 | 0.301 | 0.301 | 0.300–0.301 | 0.565 | 0.565 | 0.559–0.720 |
| Single cycle | rotate / 1,048,576 B / 2.000 | rotate | 3 | 0.000 | 0.000 | 0.229 | 0.036 | 0.038 | 0.038–0.038 | 27.488 | 0.306 | 0.305–0.311 |
| Skew swap | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.007 | 0.012 | 0.240 | 0.262 | 0.261 | 0.261–0.263 | 38.433 | 0.559 | 0.553–0.746 |
| Skew swap | dag / 1,048,576 B / 2.000 | dag | 3 | 0.008 | 0.002 | 0.393 | 4.677 | 4.688 | 4.677–4.696 | 114.667 | 5.133 | 5.125–5.152 |
| Skew swap | Full / 67,108,868 B | full | 3 | 0.000 | 0.000 | 0.230 | 2.134 | 2.131 | 2.130–2.131 | 2.456 | 2.398 | 2.395–2.407 |
| Skew swap | rotate / 1,048,576 B / 2.000 | rotate | 3 | 0.000 | 0.000 | 0.235 | 0.251 | 0.247 | 0.247–0.253 | 27.701 | 0.522 | 0.518–0.529 |
| Three blocks | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.027 | 0.295 | 0.734 | 0.736 | 0.736–0.736 | 17.973 | 1.112 | 1.107–1.143 |
| Three blocks | dag / 1,048,576 B / 2.000 | dag | 3 | 0.008 | 0.002 | 0.444 | 23.835 | 23.887 | 23.874–23.895 | 133.622 | 24.419 | 24.408–24.457 |
| Three blocks | Full / 123,033,016 B | full | 3 | 0.000 | 0.000 | 0.285 | 2.002 | 1.998 | 1.996–2.000 | 2.336 | 2.329 | 2.326–2.330 |
| Three blocks | snapshot / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.021 | 0.293 | 0.735 | 0.738 | 0.735–0.739 | 1.116 | 1.105 | 1.102–1.117 |
| Three blocks | reuse / 1,048,576 B / 2.000 | reuse | 3 | 0.008 | 0.030 | 0.327 | 0.883 | 0.888 | 0.887–0.892 | 39.153 | 1.300 | 1.299–1.325 |

</details>

<details>
<summary>RTX 5060 Ti host timing ranges (ms)</summary>

| Layout | Profile / grant / WA limit | Plan first | Plan min–max | Schedule first | Schedule min–max | Record first | Record min–max |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | auto / 1,048,576 B / 2.000 | 0.962 | 0.358–0.367 | 4.754 | 2.852–3.142 | 116.459 | 2.236–2.460 |
| Aligned 1024 | dag / 1,048,576 B / 2.000 | 1.033 | 0.358–0.724 | 0.205 | 0.200–0.245 | 114.512 | 0.764–1.563 |
| Aligned 1024 | Full / 96,165,888 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.552 | 0.469–0.477 |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | 0.224 | 0.095–0.109 | 1.038 | 0.694–0.722 | 86.547 | 0.787–0.835 |
| Aligned 256 seed 20261226 | dag / 1,048,576 B / 2.000 | 0.239 | 0.082–0.090 | 0.033 | 0.038–0.041 | 109.512 | 0.427–0.480 |
| Aligned 256 seed 20261226 | Full / 22,925,312 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.287 | 0.281–0.289 |
| Aligned 256 seed 20261227 | auto / 1,048,576 B / 2.000 | 0.219 | 0.087–0.104 | 1.002 | 0.668–0.701 | 58.386 | 0.716–0.776 |
| Aligned 256 seed 20261227 | dag / 1,048,576 B / 2.000 | 0.151 | 0.083–0.095 | 0.036 | 0.039–0.040 | 102.358 | 0.428–0.458 |
| Aligned 256 seed 20261227 | Full / 22,282,240 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.291 | 0.274–0.294 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | 0.218 | 0.094–0.108 | 1.098 | 0.701–0.733 | 57.752 | 0.786–0.821 |
| Aligned 256 seed 512 | dag / 1,048,576 B / 2.000 | 0.124 | 0.083–0.102 | 0.041 | 0.044–0.045 | 102.095 | 0.422–0.460 |
| Aligned 256 seed 512 | Full / 22,892,544 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.340 | 0.275–0.283 |
| Capture-109 | auto / 1,048,576 B / 2.000 | 1.067 | 0.183–0.206 | 0.399 | 0.334–0.355 | 59.652 | 0.860–0.869 |
| Capture-109 | dag / 1,048,576 B / 2.000 | 0.784 | 0.170–0.176 | 0.279 | 0.280–0.288 | 109.796 | 0.736–1.330 |
| Capture-109 | Full / 4,684,786,160 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.326 | 0.333–0.353 |
| Capture-254 | auto / 1,048,576 B / 2.000 | 1.642 | 0.330–0.334 | 0.608 | 0.591–0.617 | 26.533 | 1.213–1.232 |
| Capture-254 | dag / 1,048,576 B / 2.000 | 1.502 | 0.323–0.750 | 0.430 | 0.444–0.449 | 111.145 | 2.101–2.161 |
| Capture-254 | Full / 4,700,110,720 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.432 | 0.362–0.394 |
| Capture-261 | auto / 1,048,576 B / 2.000 | 1.632 | 0.338–0.340 | 0.474 | 0.462–0.471 | 55.974 | 1.022–1.033 |
| Capture-261 | dag / 1,048,576 B / 2.000 | 1.177 | 0.332–0.510 | 0.442 | 0.439–0.465 | 104.172 | 2.065–2.166 |
| Capture-261 | Full / 4,710,796,288 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.405 | 0.361–0.366 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 0.007 | 0.003–0.007 | 0.021 | 0.012–0.016 | 16.792 | 0.223–0.231 |
| Coprime rotation | dag / 1,048,576 B / 2.000 | 0.007 | 0.003–0.005 | 0.002 | 0.001–0.002 | 100.968 | 0.348–0.353 |
| Coprime rotation | Full / 16,777,212 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.249 | 0.217–0.223 |
| Coprime rotation | rotate / 1,048,576 B / 2.000 | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 28.107 | 0.233–0.236 |
| Coprime rotation | snapshot / 1,048,576 B / 2.000 | 0.007 | 0.003–0.006 | 0.009 | 0.008–0.010 | 16.695 | 0.229–0.237 |
| Coprime rotation | reuse / 1,048,576 B / 2.000 | 0.007 | 0.004–0.006 | 0.016 | 0.016–0.017 | 29.205 | 0.244–0.276 |
| Disjoint copy | auto / 1,048,576 B / 2.000 | 0.013 | 0.005–0.006 | 0.007 | 0.003–0.004 | 0.267 | 0.217–0.220 |
| Disjoint copy | dag / 1,048,576 B / 2.000 | 0.014 | 0.004–0.005 | 0.001 | 0.001–0.001 | 109.838 | 0.355–0.368 |
| Disjoint copy | Full / 33,554,432 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.228 | 0.223–0.227 |
| Disjoint copy | waves / 1,048,576 B / 2.000 | 0.006 | 0.005–0.006 | 0.003 | 0.002–0.003 | 0.245 | 0.125–0.223 |
| Equal swap | auto / 1,048,576 B / 2.000 | 0.015 | 0.007–0.007 | 0.001 | 0.001–0.001 | 27.356 | 0.393–0.433 |
| Equal swap | dag / 1,048,576 B / 2.000 | 0.006 | 0.007–0.007 | 0.001 | 0.001–0.001 | 0.389 | 0.379–0.395 |
| Equal swap | Full / 134,217,728 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.233 | 0.233–0.312 |
| Equal swap | rotate / 1,048,576 B / 2.000 | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 34.095 | 0.232–0.260 |
| Equal swap | snapshot / 1,048,576 B / 2.000 | 0.007 | 0.007–0.007 | 0.012 | 0.011–0.012 | 0.329 | 0.304–0.497 |
| Equal swap | reuse / 1,048,576 B / 2.000 | 0.007 | 0.007–0.008 | 0.013 | 0.013–0.014 | 26.232 | 0.308–0.315 |
| Fibonacci swap | auto / 1,048,576 B / 2.000 | 0.009 | 0.011–0.017 | 0.033 | 0.027–0.029 | 16.887 | 0.313–0.325 |
| Fibonacci swap | dag / 1,048,576 B / 2.000 | 0.011 | 0.011–0.012 | 0.004 | 0.004–0.004 | 101.035 | 0.454–0.457 |
| Fibonacci swap | Full / 96,631,268 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.297 | 0.284–0.295 |
| Fibonacci swap | rotate / 1,048,576 B / 2.000 | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 28.125 | 0.299–0.334 |
| Fibonacci swap | snapshot / 1,048,576 B / 2.000 | 0.009 | 0.011–0.011 | 0.017 | 0.020–0.020 | 16.816 | 0.208–0.299 |
| Fibonacci swap | reuse / 1,048,576 B / 2.000 | 0.011 | 0.010–0.011 | 0.027 | 0.028–0.029 | 0.317 | 0.329–0.363 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 0.723 | 0.149–0.220 | 4.260 | 4.227–4.236 | 29.851 | 2.473–2.578 |
| Gaps 64 | dag / 1,048,576 B / 2.000 | 0.148 | 0.145–0.183 | 0.236 | 0.223–0.251 | 113.687 | 0.687–0.794 |
| Gaps 64 | Full / 148,443,804 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.344 | 0.315–0.329 |
| Gaps 64 | waves / 1,048,576 B / 2.000 | 0.147 | 0.142–0.154 | 6.400 | 6.439–6.462 | 2.134 | 1.765–2.122 |
| Left shift 1048576 B | auto / 1,048,576 B / 2.000 | 0.008 | 0.007–0.007 | 0.011 | 0.003–0.004 | 37.898 | 0.243–0.246 |
| Left shift 1048576 B | dag / 1,048,576 B / 2.000 | 0.012 | 0.007–0.008 | 0.001 | 0.001–0.001 | 118.744 | 0.410–0.427 |
| Left shift 1048576 B | Full / 68,157,440 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.260 | 0.249–0.253 |
| Left shift 256 B | auto / 1,048,576 B / 2.000 | 0.007 | 0.006–0.007 | 0.010 | 0.003–0.003 | 40.009 | 0.227–0.256 |
| Left shift 256 B | dag / 1,048,576 B / 2.000 | 0.007 | 0.007–0.008 | 0.002 | 0.002–0.003 | 108.219 | 0.396–0.411 |
| Left shift 256 B | Full / 67,109,120 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.225 | 0.224–0.251 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 0.016 | 0.010–0.013 | 0.004 | 0.003–0.007 | 38.600 | 0.230–0.253 |
| Left shift 4096 B | dag / 1,048,576 B / 2.000 | 0.007 | 0.005–0.008 | 0.002 | 0.002–0.002 | 101.548 | 0.397–0.434 |
| Left shift 4096 B | Full / 67,112,960 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.235 | 0.236–0.240 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | 0.017 | 0.008–0.009 | 0.023 | 0.025–0.026 | 18.171 | 0.312–0.323 |
| Near-equal swap | dag / 1,048,576 B / 2.000 | 0.007 | 0.007–0.008 | 0.002 | 0.002–0.002 | 101.826 | 0.387–0.402 |
| Near-equal swap | Full / 134,217,732 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.239 | 0.229–0.233 |
| Near-equal swap | rotate / 1,048,576 B / 2.000 | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 36.099 | 0.234–0.249 |
| Random 1024 | auto / 1,048,576 B / 2.000 | 3.756 | 1.026–2.293 | 19.441 | 15.881–16.878 | 64.230 | 7.710–7.892 |
| Random 1024 | dag / 1,048,576 B / 2.000 | 1.986 | 0.972–1.351 | 1.820 | 1.848–1.872 | 102.760 | 2.201–4.364 |
| Random 1024 | Full / 2,220,906,456 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.763 | 0.569–0.597 |
| Random 16 | auto / 1,048,576 B / 2.000 | 0.021 | 0.022–0.034 | 0.094 | 0.075–0.078 | 17.053 | 0.323–0.332 |
| Random 16 | dag / 1,048,576 B / 2.000 | 0.021 | 0.018–0.023 | 0.018 | 0.017–0.019 | 102.219 | 0.437–0.484 |
| Random 16 | Full / 36,833,928 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.306 | 0.283–0.289 |
| Random 16 | snapshot / 1,048,576 B / 2.000 | 0.029 | 0.023–0.042 | 0.058 | 0.064–0.066 | 17.468 | 0.354–0.358 |
| Random 16 | reuse / 1,048,576 B / 2.000 | 0.029 | 0.021–0.033 | 0.079 | 0.079–0.085 | 0.338 | 0.319–0.420 |
| Random 256 | auto / 1,048,576 B / 2.000 | 0.916 | 0.214–0.229 | 2.699 | 2.080–2.131 | 59.830 | 1.952–1.973 |
| Random 256 | dag / 1,048,576 B / 2.000 | 0.979 | 0.213–0.321 | 0.483 | 0.470–0.694 | 115.865 | 0.828–0.932 |
| Random 256 | Full / 545,462,628 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.426 | 0.364–0.365 |
| Random 64 | auto / 1,048,576 B / 2.000 | 0.201 | 0.065–0.077 | 0.475 | 0.365–0.395 | 58.674 | 0.707–1.026 |
| Random 64 | dag / 1,048,576 B / 2.000 | 0.202 | 0.059–0.060 | 0.078 | 0.080–0.081 | 109.756 | 0.555–0.610 |
| Random 64 | Full / 126,967,976 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.344 | 0.310–0.333 |
| Random 64 seed 20261226 | auto / 1,048,576 B / 2.000 | 0.167 | 0.042–0.057 | 0.170 | 0.142–0.159 | 57.527 | 0.392–0.425 |
| Random 64 seed 20261226 | dag / 1,048,576 B / 2.000 | 0.048 | 0.033–0.049 | 0.044 | 0.046–0.049 | 101.975 | 0.367–0.402 |
| Random 64 seed 20261226 | Full / 5,814,388 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.269 | 0.234–0.242 |
| Random 64 seed 20261227 | auto / 1,048,576 B / 2.000 | 0.154 | 0.041–0.052 | 0.125 | 0.117–0.133 | 17.151 | 0.300–0.305 |
| Random 64 seed 20261227 | dag / 1,048,576 B / 2.000 | 0.049 | 0.032–0.051 | 0.044 | 0.046–0.050 | 101.773 | 0.370–0.385 |
| Random 64 seed 20261227 | Full / 5,650,576 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.256 | 0.228–0.242 |
| Random 64 seed 512 | auto / 1,048,576 B / 2.000 | 0.165 | 0.046–0.054 | 0.162 | 0.149–0.161 | 57.698 | 0.403–0.465 |
| Random 64 seed 512 | dag / 1,048,576 B / 2.000 | 0.055 | 0.032–0.049 | 0.048 | 0.050–0.053 | 101.590 | 0.364–0.400 |
| Random 64 seed 512 | Full / 5,617,308 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.280 | 0.238–0.239 |
| Right shift 1048576 B | auto / 1,048,576 B / 2.000 | 0.004 | 0.007–0.008 | 0.008 | 0.004–0.004 | 38.626 | 0.248–0.251 |
| Right shift 1048576 B | dag / 1,048,576 B / 2.000 | 0.007 | 0.006–0.010 | 0.001 | 0.001–0.002 | 109.254 | 0.391–0.456 |
| Right shift 1048576 B | Full / 68,157,440 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.271 | 0.244–0.251 |
| Right shift 256 B | auto / 1,048,576 B / 2.000 | 0.008 | 0.007–0.008 | 0.003 | 0.004–0.006 | 39.161 | 0.226–0.234 |
| Right shift 256 B | dag / 1,048,576 B / 2.000 | 0.014 | 0.004–0.009 | 0.002 | 0.002–0.002 | 118.276 | 0.384–0.447 |
| Right shift 256 B | Full / 67,109,120 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.238 | 0.229–0.247 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 0.014 | 0.007–0.008 | 0.003 | 0.004–0.004 | 37.962 | 0.237–0.373 |
| Right shift 4096 B | dag / 1,048,576 B / 2.000 | 0.016 | 0.007–0.008 | 0.002 | 0.002–0.002 | 110.979 | 0.382–0.389 |
| Right shift 4096 B | Full / 67,112,960 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.231 | 0.229–0.237 |
| Right shift 4096 B | waves / 1,048,576 B / 2.000 | 0.008 | 0.007–0.008 | 0.004 | 0.003–0.004 | 0.226 | 0.219–0.225 |
| Single cycle | auto / 1,048,576 B / 2.000 | 0.013 | 0.004–0.006 | 0.013 | 0.008–0.010 | 38.047 | 0.214–0.228 |
| Single cycle | dag / 1,048,576 B / 2.000 | 0.015 | 0.004–0.005 | 0.002 | 0.002–0.002 | 109.422 | 0.343–0.348 |
| Single cycle | Full / 16,777,216 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.224 | 0.223–0.358 |
| Single cycle | rotate / 1,048,576 B / 2.000 | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 27.390 | 0.228–0.230 |
| Skew swap | auto / 1,048,576 B / 2.000 | 0.009 | 0.006–0.008 | 0.018 | 0.011–0.012 | 38.043 | 0.233–0.423 |
| Skew swap | dag / 1,048,576 B / 2.000 | 0.007 | 0.008–0.008 | 0.002 | 0.002–0.002 | 109.884 | 0.384–0.399 |
| Skew swap | Full / 67,108,868 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.274 | 0.228–0.236 |
| Skew swap | rotate / 1,048,576 B / 2.000 | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 27.371 | 0.234–0.237 |
| Three blocks | auto / 1,048,576 B / 2.000 | 0.007 | 0.008–0.010 | 0.032 | 0.027–0.029 | 17.118 | 0.290–0.324 |
| Three blocks | dag / 1,048,576 B / 2.000 | 0.009 | 0.008–0.008 | 0.002 | 0.002–0.002 | 109.676 | 0.444–0.454 |
| Three blocks | Full / 123,033,016 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.284 | 0.284–0.288 |
| Three blocks | snapshot / 1,048,576 B / 2.000 | 0.008 | 0.008–0.010 | 0.020 | 0.020–0.021 | 0.306 | 0.287–0.301 |
| Three blocks | reuse / 1,048,576 B / 2.000 | 0.009 | 0.008–0.009 | 0.041 | 0.030–0.031 | 38.137 | 0.322–0.352 |

</details>

<details>
<summary>RTX 5060 Ti traffic and scratch</summary>

| Layout | Profile / grant / WA limit | Route | Reason / fallback | Moved B | Managed B | Scratch writes B | Peak scratch B | Managed WA | Total WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | auto / 1,048,576 B / 2.000 | reuse | reuse | 96,165,888 | 126,603,264 | 1,040,384 | 1,028,096 | 1.316509 | 1.327328 |
| Aligned 1024 | dag / 1,048,576 B / 2.000 | dag | dag | 96,165,888 | 96,165,888 | 1,048,576 | 1,048,576 | 1.000000 | 1.010904 |
| Aligned 1024 | Full / 96,165,888 B | full | — | 96,165,888 | 96,165,888 | 96,165,888 | 96,165,888 | 1.000000 | 2.000000 |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | reuse | reuse | 22,925,312 | 29,597,696 | 1,048,576 | 1,048,576 | 1.291049 | 1.336788 |
| Aligned 256 seed 20261226 | dag / 1,048,576 B / 2.000 | dag | dag | 22,925,312 | 22,925,312 | 991,232 | 991,232 | 1.000000 | 1.043237 |
| Aligned 256 seed 20261226 | Full / 22,925,312 B | full | — | 22,925,312 | 22,925,312 | 22,925,312 | 22,925,312 | 1.000000 | 2.000000 |
| Aligned 256 seed 20261227 | auto / 1,048,576 B / 2.000 | reuse | reuse | 22,282,240 | 29,573,120 | 1,040,384 | 1,040,384 | 1.327206 | 1.373897 |
| Aligned 256 seed 20261227 | dag / 1,048,576 B / 2.000 | dag | dag | 22,282,240 | 22,282,240 | 1,019,904 | 1,019,904 | 1.000000 | 1.045772 |
| Aligned 256 seed 20261227 | Full / 22,282,240 B | full | — | 22,282,240 | 22,282,240 | 22,282,240 | 22,282,240 | 1.000000 | 2.000000 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | reuse | reuse | 22,892,544 | 28,733,440 | 1,052,672 | 1,040,384 | 1.255144 | 1.301127 |
| Aligned 256 seed 512 | dag / 1,048,576 B / 2.000 | dag | dag | 22,892,544 | 22,892,544 | 1,040,384 | 1,040,384 | 1.000000 | 1.045446 |
| Aligned 256 seed 512 | Full / 22,892,544 B | full | — | 22,892,544 | 22,892,544 | 22,892,544 | 22,892,544 | 1.000000 | 2.000000 |
| Capture-109 | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 4,072,341,504 | 4,072,341,504 | 0 | 0 | 1.000000 | 1.000000 |
| Capture-109 | dag / 1,048,576 B / 2.000 | dag | dag | 4,072,341,504 | 4,072,341,504 | 996,608 | 996,608 | 1.000000 | 1.000245 |
| Capture-109 | Full / 4,684,786,160 B | full | — | 4,072,341,504 | 4,072,341,504 | 4,684,786,160 | 4,684,786,160 | 1.000000 | 2.150391 |
| Capture-254 | auto / 1,048,576 B / 2.000 | waves | bounded_open_paths | 4,023,140,352 | 4,023,140,352 | 0 | 0 | 1.000000 | 1.000000 |
| Capture-254 | dag / 1,048,576 B / 2.000 | dag | dag | 4,023,140,352 | 4,023,140,352 | 670,216 | 670,216 | 1.000000 | 1.000167 |
| Capture-254 | Full / 4,700,110,720 B | full | — | 4,023,140,352 | 4,023,140,352 | 4,700,110,720 | 4,700,110,720 | 1.000000 | 2.168269 |
| Capture-261 | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 4,027,624,448 | 4,027,624,448 | 0 | 0 | 1.000000 | 1.000000 |
| Capture-261 | dag / 1,048,576 B / 2.000 | dag | dag | 4,027,624,448 | 4,027,624,448 | 920,224 | 920,224 | 1.000000 | 1.000228 |
| Capture-261 | Full / 4,710,796,288 B | full | — | 4,027,624,448 | 4,027,624,448 | 4,710,796,288 | 4,710,796,288 | 1.000000 | 2.169622 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 16,777,212 | 16,777,212 | 8,388,608 | 1,048,576 | 1.000000 | 1.500000 |
| Coprime rotation | dag / 1,048,576 B / 2.000 | dag | dag | 16,777,212 | 16,777,212 | 1,048,576 | 1,048,576 | 1.000000 | 1.062500 |
| Coprime rotation | Full / 16,777,212 B | full | — | 16,777,212 | 16,777,212 | 16,777,212 | 16,777,212 | 1.000000 | 2.000000 |
| Coprime rotation | rotate / 1,048,576 B / 2.000 | rotate | — | 16,777,212 | 16,777,212 | 8,196 | 8,196 | 1.000000 | 1.000489 |
| Coprime rotation | snapshot / 1,048,576 B / 2.000 | snapshot | snapshot | 16,777,212 | 16,777,212 | 8,388,608 | 1,048,576 | 1.000000 | 1.500000 |
| Coprime rotation | reuse / 1,048,576 B / 2.000 | reuse | reuse | 16,777,212 | 18,874,364 | 9,433,344 | 1,044,740 | 1.125000 | 1.687271 |
| Disjoint copy | auto / 1,048,576 B / 2.000 | waves | bounded_open_paths | 16,777,216 | 16,777,216 | 0 | 0 | 1.000000 | 1.000000 |
| Disjoint copy | dag / 1,048,576 B / 2.000 | dag | dag | 16,777,216 | 16,777,216 | 0 | 0 | 1.000000 | 1.000000 |
| Disjoint copy | Full / 33,554,432 B | full | — | 16,777,216 | 16,777,216 | 33,554,432 | 33,554,432 | 1.000000 | 3.000000 |
| Disjoint copy | waves / 1,048,576 B / 2.000 | waves | bounded_open_paths | 16,777,216 | 16,777,216 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | auto / 1,048,576 B / 2.000 | dag | closed_only | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | dag / 1,048,576 B / 2.000 | dag | dag | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | Full / 134,217,728 B | full | — | 134,217,728 | 134,217,728 | 134,217,728 | 134,217,728 | 1.000000 | 2.000000 |
| Equal swap | rotate / 1,048,576 B / 2.000 | rotate | — | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | snapshot / 1,048,576 B / 2.000 | snapshot | snapshot | 134,217,728 | 134,217,728 | 67,108,864 | 1,048,576 | 1.000000 | 1.500000 |
| Equal swap | reuse / 1,048,576 B / 2.000 | snapshot | snapshot | 134,217,728 | 134,217,728 | 67,108,864 | 1,015,808 | 1.000000 | 1.500000 |
| Fibonacci swap | auto / 1,048,576 B / 2.000 | reuse | reuse | 96,631,268 | 126,884,808 | 31,039,212 | 1,024,988 | 1.313082 | 1.634295 |
| Fibonacci swap | dag / 1,048,576 B / 2.000 | dag | dag | 96,631,268 | 96,631,268 | 1,039,048 | 1,039,048 | 1.000000 | 1.010753 |
| Fibonacci swap | Full / 96,631,268 B | full | — | 96,631,268 | 96,631,268 | 96,631,268 | 96,631,268 | 1.000000 | 2.000000 |
| Fibonacci swap | rotate / 1,048,576 B / 2.000 | rotate | — | 96,631,268 | 96,631,268 | 47,208 | 47,208 | 1.000000 | 1.000489 |
| Fibonacci swap | snapshot / 1,048,576 B / 2.000 | snapshot | snapshot | 96,631,268 | 96,631,268 | 785,672 | 785,672 | 1.000000 | 1.008131 |
| Fibonacci swap | reuse / 1,048,576 B / 2.000 | reuse | reuse | 96,631,268 | 126,884,808 | 31,039,212 | 1,024,988 | 1.313082 | 1.634295 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | dag / 1,048,576 B / 2.000 | dag | dag | 146,407,780 | 146,407,780 | 1,022,988 | 1,022,988 | 1.000000 | 1.006987 |
| Gaps 64 | Full / 148,443,804 B | full | — | 146,407,780 | 146,407,780 | 148,443,804 | 148,443,804 | 1.000000 | 2.013907 |
| Gaps 64 | waves / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Left shift 1048576 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Left shift 1048576 B | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Left shift 1048576 B | Full / 68,157,440 B | full | — | 67,108,864 | 67,108,864 | 68,157,440 | 68,157,440 | 1.000000 | 2.015625 |
| Left shift 256 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,320 | 1,048,320 | 1.000000 | 1.015621 |
| Left shift 256 B | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,864 | 67,108,864 | 1,048,320 | 1,048,320 | 1.000000 | 1.015621 |
| Left shift 256 B | Full / 67,109,120 B | full | — | 67,108,864 | 67,108,864 | 67,109,120 | 67,109,120 | 1.000000 | 2.000004 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Left shift 4096 B | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,864 | 67,108,864 | 1,044,480 | 1,044,480 | 1.000000 | 1.015564 |
| Left shift 4096 B | Full / 67,112,960 B | full | — | 67,108,864 | 67,108,864 | 67,112,960 | 67,112,960 | 1.000000 | 2.000061 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 134,217,732 | 134,217,732 | 67,108,868 | 1,048,576 | 1.000000 | 1.500000 |
| Near-equal swap | dag / 1,048,576 B / 2.000 | dag | dag | 134,217,732 | 134,217,732 | 1,040,448 | 1,040,448 | 1.000000 | 1.007752 |
| Near-equal swap | Full / 134,217,732 B | full | — | 134,217,732 | 134,217,732 | 134,217,732 | 134,217,732 | 1.000000 | 2.000000 |
| Near-equal swap | rotate / 1,048,576 B / 2.000 | rotate | — | 134,217,732 | 134,217,732 | 65,572 | 65,572 | 1.000000 | 1.000489 |
| Random 1024 | auto / 1,048,576 B / 2.000 | reuse | reuse | 2,220,906,456 | 2,732,926,944 | 916,640 | 916,640 | 1.230546 | 1.230958 |
| Random 1024 | dag / 1,048,576 B / 2.000 | dag | dag | 2,220,906,456 | 2,220,906,456 | 1,048,108 | 1,048,108 | 1.000000 | 1.000472 |
| Random 1024 | Full / 2,220,906,456 B | full | — | 2,220,906,456 | 2,220,906,456 | 2,220,906,456 | 2,220,906,456 | 1.000000 | 2.000000 |
| Random 16 | auto / 1,048,576 B / 2.000 | reuse | reuse | 36,833,928 | 43,992,712 | 8,095,232 | 1,039,584 | 1.194353 | 1.414129 |
| Random 16 | dag / 1,048,576 B / 2.000 | dag | dag | 36,833,928 | 36,833,928 | 1,023,172 | 1,023,172 | 1.000000 | 1.027778 |
| Random 16 | Full / 36,833,928 B | full | — | 36,833,928 | 36,833,928 | 36,833,928 | 36,833,928 | 1.000000 | 2.000000 |
| Random 16 | snapshot / 1,048,576 B / 2.000 | snapshot | snapshot | 36,833,928 | 36,833,928 | 1,045,228 | 1,045,228 | 1.000000 | 1.028377 |
| Random 16 | reuse / 1,048,576 B / 2.000 | reuse | reuse | 36,833,928 | 43,992,712 | 8,095,232 | 1,039,584 | 1.194353 | 1.414129 |
| Random 256 | auto / 1,048,576 B / 2.000 | reuse | reuse | 545,462,628 | 665,069,244 | 923,200 | 917,456 | 1.219276 | 1.220968 |
| Random 256 | dag / 1,048,576 B / 2.000 | dag | dag | 545,462,628 | 545,462,628 | 1,046,968 | 1,046,968 | 1.000000 | 1.001919 |
| Random 256 | Full / 545,462,628 B | full | — | 545,462,628 | 545,462,628 | 545,462,628 | 545,462,628 | 1.000000 | 2.000000 |
| Random 64 | auto / 1,048,576 B / 2.000 | reuse | reuse | 126,967,976 | 156,551,756 | 2,385,244 | 1,013,728 | 1.233002 | 1.251788 |
| Random 64 | dag / 1,048,576 B / 2.000 | dag | dag | 126,967,976 | 126,967,976 | 1,040,760 | 1,040,760 | 1.000000 | 1.008197 |
| Random 64 | Full / 126,967,976 B | full | — | 126,967,976 | 126,967,976 | 126,967,976 | 126,967,976 | 1.000000 | 2.000000 |
| Random 64 seed 20261226 | auto / 1,048,576 B / 2.000 | reuse | reuse | 5,814,388 | 7,380,588 | 1,043,916 | 1,043,916 | 1.269366 | 1.448906 |
| Random 64 seed 20261226 | dag / 1,048,576 B / 2.000 | dag | dag | 5,814,388 | 5,814,388 | 969,100 | 969,100 | 1.000000 | 1.166673 |
| Random 64 seed 20261226 | Full / 5,814,388 B | full | — | 5,814,388 | 5,814,388 | 5,814,388 | 5,814,388 | 1.000000 | 2.000000 |
| Random 64 seed 20261227 | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 5,650,576 | 5,650,576 | 1,041,632 | 1,041,632 | 1.000000 | 1.184341 |
| Random 64 seed 20261227 | dag / 1,048,576 B / 2.000 | dag | dag | 5,650,576 | 5,650,576 | 941,776 | 941,776 | 1.000000 | 1.166669 |
| Random 64 seed 20261227 | Full / 5,650,576 B | full | — | 5,650,576 | 5,650,576 | 5,650,576 | 5,650,576 | 1.000000 | 2.000000 |
| Random 64 seed 512 | auto / 1,048,576 B / 2.000 | reuse | reuse | 5,617,308 | 6,940,524 | 1,046,228 | 1,046,228 | 1.235561 | 1.421811 |
| Random 64 seed 512 | dag / 1,048,576 B / 2.000 | dag | dag | 5,617,308 | 5,617,308 | 936,224 | 936,224 | 1.000000 | 1.166668 |
| Random 64 seed 512 | Full / 5,617,308 B | full | — | 5,617,308 | 5,617,308 | 5,617,308 | 5,617,308 | 1.000000 | 2.000000 |
| Right shift 1048576 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Right shift 1048576 B | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Right shift 1048576 B | Full / 68,157,440 B | full | — | 67,108,864 | 67,108,864 | 68,157,440 | 68,157,440 | 1.000000 | 2.015625 |
| Right shift 256 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,320 | 1,048,320 | 1.000000 | 1.015621 |
| Right shift 256 B | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,864 | 67,108,864 | 1,048,320 | 1,048,320 | 1.000000 | 1.015621 |
| Right shift 256 B | Full / 67,109,120 B | full | — | 67,108,864 | 67,108,864 | 67,109,120 | 67,109,120 | 1.000000 | 2.000004 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Right shift 4096 B | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,864 | 67,108,864 | 1,044,480 | 1,044,480 | 1.000000 | 1.015564 |
| Right shift 4096 B | Full / 67,112,960 B | full | — | 67,108,864 | 67,108,864 | 67,112,960 | 67,112,960 | 1.000000 | 2.000061 |
| Right shift 4096 B | waves / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Single cycle | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 16,777,216 | 16,777,216 | 1,048,324 | 1,048,324 | 1.000000 | 1.062485 |
| Single cycle | dag / 1,048,576 B / 2.000 | dag | dag | 16,777,216 | 16,777,216 | 1,048,576 | 1,048,576 | 1.000000 | 1.062500 |
| Single cycle | Full / 16,777,216 B | full | — | 16,777,216 | 16,777,216 | 16,777,216 | 16,777,216 | 1.000000 | 2.000000 |
| Single cycle | rotate / 1,048,576 B / 2.000 | rotate | — | 16,777,216 | 16,777,216 | 8,200 | 8,200 | 1.000000 | 1.000489 |
| Skew swap | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 67,108,868 | 67,108,868 | 1,048,324 | 1,048,324 | 1.000000 | 1.015621 |
| Skew swap | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,868 | 67,108,868 | 1,032,448 | 1,032,448 | 1.000000 | 1.015385 |
| Skew swap | Full / 67,108,868 B | full | — | 67,108,868 | 67,108,868 | 67,108,868 | 67,108,868 | 1.000000 | 2.000000 |
| Skew swap | rotate / 1,048,576 B / 2.000 | rotate | — | 67,108,868 | 67,108,868 | 32,788 | 32,788 | 1.000000 | 1.000489 |
| Three blocks | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |
| Three blocks | dag / 1,048,576 B / 2.000 | dag | dag | 123,033,016 | 123,033,016 | 1,042,656 | 1,042,656 | 1.000000 | 1.008475 |
| Three blocks | Full / 123,033,016 B | full | — | 123,033,016 | 123,033,016 | 123,033,016 | 123,033,016 | 1.000000 | 2.000000 |
| Three blocks | snapshot / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |
| Three blocks | reuse / 1,048,576 B / 2.000 | reuse | reuse | 123,033,016 | 153,791,272 | 34,576,592 | 1,021,604 | 1.250000 | 1.531035 |

</details>

<details>
<summary>RTX 5060 Ti movement commands</summary>

| Layout | Profile / grant / WA limit | Logical transfers | Move cmds | Copy cmds | Copy regions | Dispatches | Barriers | Command bound | Chains | Waves |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | auto / 1,048,576 B / 2.000 | 12,362 | 18 | 0 | 0 | 18 | 20 | 2,244 | 0 | 0 |
| Aligned 1024 | dag / 1,048,576 B / 2.000 | 24,303,616 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Aligned 1024 | Full / 96,165,888 B | 1,024 | 2 | 2 | 1,024 | 0 | 3 | 0 | 0 | 0 |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | 2,917 | 7 | 0 | 0 | 7 | 9 | 656 | 0 | 0 |
| Aligned 256 seed 20261226 | dag / 1,048,576 B / 2.000 | 5,979,136 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Aligned 256 seed 20261226 | Full / 22,925,312 B | 256 | 2 | 2 | 256 | 0 | 3 | 0 | 0 | 0 |
| Aligned 256 seed 20261227 | auto / 1,048,576 B / 2.000 | 2,691 | 4 | 0 | 0 | 4 | 5 | 672 | 0 | 0 |
| Aligned 256 seed 20261227 | dag / 1,048,576 B / 2.000 | 5,825,536 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Aligned 256 seed 20261227 | Full / 22,282,240 B | 255 | 2 | 2 | 255 | 0 | 3 | 0 | 0 | 0 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | 3,043 | 7 | 0 | 0 | 7 | 8 | 625 | 0 | 0 |
| Aligned 256 seed 512 | dag / 1,048,576 B / 2.000 | 5,983,232 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Aligned 256 seed 512 | Full / 22,892,544 B | 256 | 2 | 2 | 256 | 0 | 3 | 0 | 0 | 0 |
| Capture-109 | auto / 1,048,576 B / 2.000 | 1,802 | 144 | 0 | 0 | 144 | 145 | 1,802 | 0 | 142 |
| Capture-109 | dag / 1,048,576 B / 2.000 | 1,018,334,528 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Capture-109 | Full / 4,684,786,160 B | 112 | 14 | 14 | 112 | 0 | 3 | 0 | 0 | 0 |
| Capture-254 | auto / 1,048,576 B / 2.000 | 3,132 | 74 | 0 | 0 | 74 | 75 | 3,132 | 0 | 74 |
| Capture-254 | dag / 1,048,576 B / 2.000 | 1,005,952,642 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Capture-254 | Full / 4,700,110,720 B | 258 | 75 | 75 | 258 | 0 | 3 | 0 | 0 | 0 |
| Capture-261 | auto / 1,048,576 B / 2.000 | 2,321 | 61 | 0 | 0 | 61 | 62 | 2,321 | 0 | 59 |
| Capture-261 | dag / 1,048,576 B / 2.000 | 1,007,136,168 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Capture-261 | Full / 4,710,796,288 B | 265 | 53 | 53 | 265 | 0 | 3 | 0 | 0 | 0 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 29 | 11 | 3 | 5 | 8 | 12 | 13 | 8 | 0 |
| Coprime rotation | dag / 1,048,576 B / 2.000 | 4,456,447 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Coprime rotation | Full / 16,777,212 B | 3 | 2 | 2 | 3 | 0 | 3 | 0 | 0 | 0 |
| Coprime rotation | rotate / 1,048,576 B / 2.000 | 4,196,352 | 2 | 0 | 0 | 2 | 3 | 0 | 0 | 0 |
| Coprime rotation | snapshot / 1,048,576 B / 2.000 | 29 | 11 | 3 | 5 | 8 | 12 | 13 | 8 | 0 |
| Coprime rotation | reuse / 1,048,576 B / 2.000 | 39 | 19 | 5 | 6 | 14 | 21 | 20 | 12 | 0 |
| Disjoint copy | auto / 1,048,576 B / 2.000 | 1 | 1 | 1 | 1 | 0 | 2 | 1 | 0 | 1 |
| Disjoint copy | dag / 1,048,576 B / 2.000 | 4,194,304 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Disjoint copy | Full / 33,554,432 B | 3 | 3 | 3 | 3 | 0 | 3 | 0 | 0 | 0 |
| Disjoint copy | waves / 1,048,576 B / 2.000 | 1 | 1 | 1 | 1 | 0 | 2 | 1 | 0 | 1 |
| Equal swap | auto / 1,048,576 B / 2.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Equal swap | dag / 1,048,576 B / 2.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Equal swap | Full / 134,217,728 B | 3 | 2 | 2 | 3 | 0 | 3 | 0 | 0 | 0 |
| Equal swap | rotate / 1,048,576 B / 2.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 0 | 0 | 0 |
| Equal swap | snapshot / 1,048,576 B / 2.000 | 192 | 64 | 0 | 0 | 64 | 65 | 64 | 64 | 0 |
| Equal swap | reuse / 1,048,576 B / 2.000 | 201 | 67 | 0 | 0 | 67 | 68 | 67 | 67 | 0 |
| Fibonacci swap | auto / 1,048,576 B / 2.000 | 174 | 36 | 1 | 2 | 35 | 37 | 37 | 35 | 0 |
| Fibonacci swap | dag / 1,048,576 B / 2.000 | 24,417,579 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Fibonacci swap | Full / 96,631,268 B | 3 | 2 | 2 | 3 | 0 | 3 | 0 | 0 | 0 |
| Fibonacci swap | rotate / 1,048,576 B / 2.000 | 24,169,619 | 2 | 0 | 0 | 2 | 3 | 0 | 0 | 0 |
| Fibonacci swap | snapshot / 1,048,576 B / 2.000 | 235 | 19 | 1 | 2 | 18 | 20 | 20 | 18 | 0 |
| Fibonacci swap | reuse / 1,048,576 B / 2.000 | 174 | 36 | 1 | 2 | 35 | 37 | 37 | 35 | 0 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 9,033 | 496 | 0 | 0 | 496 | 497 | 9,033 | 0 | 496 |
| Gaps 64 | dag / 1,048,576 B / 2.000 | 36,857,692 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Gaps 64 | Full / 148,443,804 B | 65 | 2 | 2 | 65 | 0 | 3 | 0 | 0 | 0 |
| Gaps 64 | waves / 1,048,576 B / 2.000 | 9,033 | 496 | 496 | 9,033 | 0 | 497 | 9,033 | 0 | 496 |
| Left shift 1048576 B | auto / 1,048,576 B / 2.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Left shift 1048576 B | dag / 1,048,576 B / 2.000 | 17,039,360 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Left shift 1048576 B | Full / 68,157,440 B | 2 | 2 | 2 | 2 | 0 | 3 | 0 | 0 | 0 |
| Left shift 256 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Left shift 256 B | dag / 1,048,576 B / 2.000 | 17,039,296 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Left shift 256 B | Full / 67,109,120 B | 2 | 2 | 2 | 2 | 0 | 3 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Left shift 4096 B | dag / 1,048,576 B / 2.000 | 17,038,336 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Left shift 4096 B | Full / 67,112,960 B | 2 | 2 | 2 | 2 | 0 | 3 | 0 | 0 | 0 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | 197 | 67 | 3 | 5 | 64 | 68 | 69 | 64 | 0 |
| Near-equal swap | dag / 1,048,576 B / 2.000 | 33,814,545 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Near-equal swap | Full / 134,217,732 B | 3 | 2 | 2 | 3 | 0 | 3 | 0 | 0 | 0 |
| Near-equal swap | rotate / 1,048,576 B / 2.000 | 33,570,826 | 2 | 0 | 0 | 2 | 3 | 0 | 0 | 0 |
| Random 1024 | auto / 1,048,576 B / 2.000 | 47,122 | 7 | 0 | 0 | 7 | 8 | 7,581 | 0 | 0 |
| Random 1024 | dag / 1,048,576 B / 2.000 | 555,488,641 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 1024 | Full / 2,220,906,456 B | 1,025 | 2 | 2 | 1,025 | 0 | 3 | 0 | 0 | 0 |
| Random 16 | auto / 1,048,576 B / 2.000 | 278 | 43 | 4 | 20 | 39 | 44 | 59 | 39 | 0 |
| Random 16 | dag / 1,048,576 B / 2.000 | 9,464,275 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 16 | Full / 36,833,928 B | 16 | 2 | 2 | 16 | 0 | 3 | 0 | 0 | 0 |
| Random 16 | snapshot / 1,048,576 B / 2.000 | 856 | 68 | 1 | 15 | 67 | 69 | 82 | 67 | 0 |
| Random 16 | reuse / 1,048,576 B / 2.000 | 278 | 43 | 4 | 20 | 39 | 44 | 59 | 39 | 0 |
| Random 256 | auto / 1,048,576 B / 2.000 | 10,713 | 35 | 0 | 0 | 35 | 36 | 1,704 | 0 | 0 |
| Random 256 | dag / 1,048,576 B / 2.000 | 136,627,399 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 256 | Full / 545,462,628 B | 255 | 2 | 2 | 255 | 0 | 3 | 0 | 0 | 0 |
| Random 64 | auto / 1,048,576 B / 2.000 | 1,538 | 9 | 0 | 0 | 9 | 10 | 306 | 0 | 0 |
| Random 64 | dag / 1,048,576 B / 2.000 | 32,002,184 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 64 | Full / 126,967,976 B | 63 | 2 | 2 | 63 | 0 | 3 | 0 | 0 | 0 |
| Random 64 seed 20261226 | auto / 1,048,576 B / 2.000 | 583 | 3 | 0 | 0 | 3 | 4 | 185 | 0 | 0 |
| Random 64 seed 20261226 | dag / 1,048,576 B / 2.000 | 1,695,872 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 64 seed 20261226 | Full / 5,814,388 B | 65 | 2 | 2 | 65 | 0 | 3 | 0 | 0 | 0 |
| Random 64 seed 20261227 | auto / 1,048,576 B / 2.000 | 479 | 65 | 3 | 65 | 62 | 66 | 127 | 62 | 0 |
| Random 64 seed 20261227 | dag / 1,048,576 B / 2.000 | 1,648,088 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 64 seed 20261227 | Full / 5,650,576 B | 64 | 2 | 2 | 64 | 0 | 3 | 0 | 0 | 0 |
| Random 64 seed 512 | auto / 1,048,576 B / 2.000 | 615 | 3 | 0 | 0 | 3 | 4 | 194 | 0 | 0 |
| Random 64 seed 512 | dag / 1,048,576 B / 2.000 | 1,638,383 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 64 seed 512 | Full / 5,617,308 B | 65 | 2 | 2 | 65 | 0 | 3 | 0 | 0 | 0 |
| Right shift 1048576 B | auto / 1,048,576 B / 2.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Right shift 1048576 B | dag / 1,048,576 B / 2.000 | 17,039,360 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Right shift 1048576 B | Full / 68,157,440 B | 2 | 2 | 2 | 2 | 0 | 3 | 0 | 0 | 0 |
| Right shift 256 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Right shift 256 B | dag / 1,048,576 B / 2.000 | 17,039,296 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Right shift 256 B | Full / 67,109,120 B | 2 | 2 | 2 | 2 | 0 | 3 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Right shift 4096 B | dag / 1,048,576 B / 2.000 | 17,038,336 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Right shift 4096 B | Full / 67,112,960 B | 2 | 2 | 2 | 2 | 0 | 3 | 0 | 0 | 0 |
| Right shift 4096 B | waves / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Single cycle | auto / 1,048,576 B / 2.000 | 6 | 6 | 4 | 5 | 2 | 7 | 7 | 0 | 0 |
| Single cycle | dag / 1,048,576 B / 2.000 | 4,456,448 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Single cycle | Full / 16,777,216 B | 3 | 2 | 2 | 3 | 0 | 3 | 0 | 0 | 0 |
| Single cycle | rotate / 1,048,576 B / 2.000 | 4,196,354 | 2 | 0 | 0 | 2 | 3 | 0 | 0 | 0 |
| Skew swap | auto / 1,048,576 B / 2.000 | 6 | 6 | 4 | 5 | 2 | 7 | 7 | 0 | 0 |
| Skew swap | dag / 1,048,576 B / 2.000 | 17,035,329 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Skew swap | Full / 67,108,868 B | 3 | 2 | 2 | 3 | 0 | 3 | 0 | 0 | 0 |
| Skew swap | rotate / 1,048,576 B / 2.000 | 16,785,414 | 2 | 0 | 0 | 2 | 3 | 0 | 0 | 0 |
| Three blocks | auto / 1,048,576 B / 2.000 | 149 | 16 | 3 | 4 | 13 | 17 | 17 | 13 | 0 |
| Three blocks | dag / 1,048,576 B / 2.000 | 31,018,918 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Three blocks | Full / 123,033,016 B | 3 | 2 | 2 | 3 | 0 | 3 | 0 | 0 | 0 |
| Three blocks | snapshot / 1,048,576 B / 2.000 | 149 | 16 | 3 | 4 | 13 | 17 | 17 | 13 | 0 |
| Three blocks | reuse / 1,048,576 B / 2.000 | 190 | 48 | 10 | 11 | 38 | 50 | 49 | 34 | 0 |

</details>

<details>
<summary>RTX 5060 Ti schedule counters</summary>

| Layout | Profile / grant / WA limit | Program calls | Blocked repeats | DAG workers | Metadata B |
| --- | --- | --- | --- | --- | --- |
| Aligned 1024 | auto / 1,048,576 B / 2.000 | 12,362 | 0 | 0 | 172,120 |
| Aligned 1024 | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 998,344 |
| Aligned 1024 | Full / 96,165,888 B | 0 | 0 | 0 | 0 |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | 2,917 | 0 | 0 | 45,816 |
| Aligned 256 seed 20261226 | dag / 1,048,576 B / 2.000 | 0 | 0 | 261,120 | 245,176 |
| Aligned 256 seed 20261226 | Full / 22,925,312 B | 0 | 0 | 0 | 0 |
| Aligned 256 seed 20261227 | auto / 1,048,576 B / 2.000 | 2,691 | 0 | 0 | 45,144 |
| Aligned 256 seed 20261227 | dag / 1,048,576 B / 2.000 | 0 | 0 | 254,976 | 233,080 |
| Aligned 256 seed 20261227 | Full / 22,282,240 B | 0 | 0 | 0 | 0 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | 3,043 | 1 | 0 | 45,592 |
| Aligned 256 seed 512 | dag / 1,048,576 B / 2.000 | 0 | 0 | 264,192 | 256,016 |
| Aligned 256 seed 512 | Full / 22,892,544 B | 0 | 0 | 0 | 0 |
| Capture-109 | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 86,448 |
| Capture-109 | dag / 1,048,576 B / 2.000 | 0 | 0 | 84,828,064 | 941,792 |
| Capture-109 | Full / 4,684,786,160 B | 0 | 0 | 0 | 0 |
| Capture-254 | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 150,336 |
| Capture-254 | dag / 1,048,576 B / 2.000 | 0 | 0 | 110,049,922 | 1,551,728 |
| Capture-254 | Full / 4,700,110,720 B | 0 | 0 | 0 | 0 |
| Capture-261 | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 111,360 |
| Capture-261 | dag / 1,048,576 B / 2.000 | 0 | 0 | 106,694,312 | 1,625,472 |
| Capture-261 | Full / 4,710,796,288 B | 0 | 0 | 0 | 0 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 29 | 8 | 0 | 0 |
| Coprime rotation | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 664 |
| Coprime rotation | Full / 16,777,212 B | 0 | 0 | 0 | 0 |
| Coprime rotation | rotate / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Coprime rotation | snapshot / 1,048,576 B / 2.000 | 29 | 8 | 0 | 0 |
| Coprime rotation | reuse / 1,048,576 B / 2.000 | 39 | 7 | 0 | 0 |
| Disjoint copy | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Disjoint copy | dag / 1,048,576 B / 2.000 | 0 | 0 | 4,194,304 | 312 |
| Disjoint copy | Full / 33,554,432 B | 0 | 0 | 0 | 0 |
| Disjoint copy | waves / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Equal swap | auto / 1,048,576 B / 2.000 | 0 | 0 | 16,777,216 | 328 |
| Equal swap | dag / 1,048,576 B / 2.000 | 0 | 0 | 16,777,216 | 328 |
| Equal swap | Full / 134,217,728 B | 0 | 0 | 0 | 0 |
| Equal swap | rotate / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Equal swap | snapshot / 1,048,576 B / 2.000 | 192 | 0 | 0 | 0 |
| Equal swap | reuse / 1,048,576 B / 2.000 | 201 | 0 | 0 | 0 |
| Fibonacci swap | auto / 1,048,576 B / 2.000 | 174 | 0 | 0 | 0 |
| Fibonacci swap | dag / 1,048,576 B / 2.000 | 0 | 0 | 259,762 | 6,296 |
| Fibonacci swap | Full / 96,631,268 B | 0 | 0 | 0 | 0 |
| Fibonacci swap | rotate / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Fibonacci swap | snapshot / 1,048,576 B / 2.000 | 235 | 0 | 0 | 0 |
| Fibonacci swap | reuse / 1,048,576 B / 2.000 | 174 | 0 | 0 | 0 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 433,584 |
| Gaps 64 | dag / 1,048,576 B / 2.000 | 0 | 0 | 755,722 | 740,232 |
| Gaps 64 | Full / 148,443,804 B | 0 | 0 | 0 | 0 |
| Gaps 64 | waves / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 1048576 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 1048576 B | dag / 1,048,576 B / 2.000 | 0 | 0 | 524,288 | 488 |
| Left shift 1048576 B | Full / 68,157,440 B | 0 | 0 | 0 | 0 |
| Left shift 256 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 256 B | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 488 |
| Left shift 256 B | Full / 67,109,120 B | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 488 |
| Left shift 4096 B | Full / 67,112,960 B | 0 | 0 | 0 | 0 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | 197 | 64 | 0 | 0 |
| Near-equal swap | dag / 1,048,576 B / 2.000 | 0 | 0 | 260,112 | 664 |
| Near-equal swap | Full / 134,217,732 B | 0 | 0 | 0 | 0 |
| Near-equal swap | rotate / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Random 1024 | auto / 1,048,576 B / 2.000 | 47,122 | 0 | 0 | 614,128 |
| Random 1024 | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,027 | 4,575,720 |
| Random 1024 | Full / 2,220,906,456 B | 0 | 0 | 0 | 0 |
| Random 16 | auto / 1,048,576 B / 2.000 | 278 | 0 | 0 | 0 |
| Random 16 | dag / 1,048,576 B / 2.000 | 0 | 0 | 255,793 | 59,016 |
| Random 16 | Full / 36,833,928 B | 0 | 0 | 0 | 0 |
| Random 16 | snapshot / 1,048,576 B / 2.000 | 856 | 0 | 0 | 0 |
| Random 16 | reuse / 1,048,576 B / 2.000 | 278 | 0 | 0 | 0 |
| Random 256 | auto / 1,048,576 B / 2.000 | 10,713 | 0 | 0 | 138,536 |
| Random 256 | dag / 1,048,576 B / 2.000 | 0 | 0 | 261,742 | 1,142,408 |
| Random 256 | Full / 545,462,628 B | 0 | 0 | 0 | 0 |
| Random 64 | auto / 1,048,576 B / 2.000 | 1,538 | 2 | 0 | 22,976 |
| Random 64 | dag / 1,048,576 B / 2.000 | 0 | 0 | 260,190 | 267,888 |
| Random 64 | Full / 126,967,976 B | 0 | 0 | 0 | 0 |
| Random 64 seed 20261226 | auto / 1,048,576 B / 2.000 | 583 | 0 | 0 | 11,608 |
| Random 64 seed 20261226 | dag / 1,048,576 B / 2.000 | 0 | 0 | 242,275 | 196,136 |
| Random 64 seed 20261226 | Full / 5,814,388 B | 0 | 0 | 0 | 0 |
| Random 64 seed 20261227 | auto / 1,048,576 B / 2.000 | 479 | 0 | 0 | 0 |
| Random 64 seed 20261227 | dag / 1,048,576 B / 2.000 | 0 | 0 | 235,444 | 203,352 |
| Random 64 seed 20261227 | Full / 5,650,576 B | 0 | 0 | 0 | 0 |
| Random 64 seed 512 | auto / 1,048,576 B / 2.000 | 615 | 0 | 0 | 11,928 |
| Random 64 seed 512 | dag / 1,048,576 B / 2.000 | 0 | 0 | 234,056 | 201,928 |
| Random 64 seed 512 | Full / 5,617,308 B | 0 | 0 | 0 | 0 |
| Right shift 1048576 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Right shift 1048576 B | dag / 1,048,576 B / 2.000 | 0 | 0 | 524,288 | 488 |
| Right shift 1048576 B | Full / 68,157,440 B | 0 | 0 | 0 | 0 |
| Right shift 256 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Right shift 256 B | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 488 |
| Right shift 256 B | Full / 67,109,120 B | 0 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Right shift 4096 B | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 488 |
| Right shift 4096 B | Full / 67,112,960 B | 0 | 0 | 0 | 0 |
| Right shift 4096 B | waves / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Single cycle | auto / 1,048,576 B / 2.000 | 6 | 0 | 0 | 0 |
| Single cycle | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 488 |
| Single cycle | Full / 16,777,216 B | 0 | 0 | 0 | 0 |
| Single cycle | rotate / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Skew swap | auto / 1,048,576 B / 2.000 | 6 | 0 | 0 | 0 |
| Skew swap | dag / 1,048,576 B / 2.000 | 0 | 0 | 258,112 | 488 |
| Skew swap | Full / 67,108,868 B | 0 | 0 | 0 | 0 |
| Skew swap | rotate / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Three blocks | auto / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |
| Three blocks | dag / 1,048,576 B / 2.000 | 0 | 0 | 260,664 | 840 |
| Three blocks | Full / 123,033,016 B | 0 | 0 | 0 | 0 |
| Three blocks | snapshot / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |
| Three blocks | reuse / 1,048,576 B / 2.000 | 190 | 3 | 0 | 0 |

</details>

<details>
<summary>Arc A770 timings (ms)</summary>

| Layout | Profile / grant / WA limit | Route | Trials | Plan med. | Schedule med. | Record med. | GPU first | GPU med. | GPU min–max | Total first | Total med. | Total min–max |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.810 | 4.762 | 1.760 | 1.046 | 1.152 | 1.137–1.188 | 8.802 | 9.119 | 8.980–9.455 |
| Aligned 1024 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.350 | 0.217 | 0.899 | 21.581 | 20.893 | 18.884–22.048 | 26.822 | 23.064 | 20.424–24.211 |
| Aligned 1024 | Full / 96,165,888 B | full | 3 | 0.000 | 0.000 | 2.199 | 8.464 | 8.663 | 7.840–8.880 | 12.370 | 11.239 | 10.387–11.431 |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.104 | 0.690 | 0.484 | 0.403 | 0.388 | 0.383–0.422 | 2.431 | 2.074 | 2.049–2.245 |
| Aligned 256 seed 20261226 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.086 | 0.038 | 0.179 | 6.353 | 6.337 | 6.306–6.623 | 8.936 | 7.021 | 7.012–7.341 |
| Aligned 256 seed 20261226 | Full / 22,925,312 B | full | 3 | 0.000 | 0.000 | 0.557 | 2.152 | 2.146 | 2.143–2.155 | 3.511 | 3.043 | 3.031–3.046 |
| Aligned 256 seed 20261227 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.096 | 0.664 | 0.455 | 0.268 | 0.258 | 0.258–0.270 | 2.788 | 1.879 | 1.858–2.482 |
| Aligned 256 seed 20261227 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.085 | 0.033 | 0.181 | 6.276 | 6.305 | 6.267–6.655 | 7.985 | 7.057 | 6.959–7.358 |
| Aligned 256 seed 20261227 | Full / 22,282,240 B | full | 3 | 0.000 | 0.000 | 0.555 | 2.163 | 2.173 | 2.146–2.193 | 3.392 | 3.088 | 3.036–3.105 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.097 | 0.707 | 0.486 | 0.334 | 0.343 | 0.330–0.345 | 3.180 | 2.060 | 2.010–2.060 |
| Aligned 256 seed 512 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.088 | 0.037 | 0.193 | 6.443 | 6.401 | 6.377–6.468 | 8.219 | 7.111 | 7.082–7.204 |
| Aligned 256 seed 512 | Full / 22,892,544 B | full | 3 | 0.000 | 0.000 | 0.554 | 2.256 | 2.134 | 2.133–2.139 | 3.685 | 3.024 | 3.012–3.035 |
| Capture-109 | auto / 1,048,576 B / 2.000 | waves + Bands | 3 | 0.172 | 0.320 | 0.463 | 30.618 | 29.793 | 28.305–29.833 | 32.543 | 31.174 | 29.956–31.286 |
| Capture-109 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.167 | 0.282 | 0.645 | 2,942.292 | 2,935.037 | 2,933.980–2,936.091 | 2,946.376 | 2,936.522 | 2,935.875–2,937.578 |
| Capture-109 | Full / 4,684,786,160 B | full | 3 | 0.000 | 0.000 | 0.419 | 57.044 | 57.059 | 56.934–57.061 | 58.914 | 57.738 | 57.651–58.028 |
| Capture-254 | auto / 1,048,576 B / 2.000 | waves + Bands | 3 | 0.325 | 0.591 | 0.842 | 44.632 | 44.976 | 44.559–50.232 | 47.335 | 47.144 | 47.115–52.410 |
| Capture-254 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.330 | 0.449 | 3.638 | 7,804.448 | 7,815.754 | 7,814.571–7,816.589 | 7,809.421 | 7,819.839 | 7,818.849–7,821.895 |
| Capture-254 | Full / 4,700,110,720 B | full | 3 | 0.000 | 0.000 | 0.688 | 56.177 | 55.248 | 55.100–55.279 | 57.554 | 56.339 | 56.256–56.484 |
| Capture-261 | auto / 1,048,576 B / 2.000 | waves + Bands | 3 | 0.502 | 0.512 | 0.679 | 36.778 | 37.129 | 35.581–38.109 | 40.143 | 39.395 | 38.004–40.462 |
| Capture-261 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.336 | 0.458 | 2.089 | 5,316.795 | 5,322.667 | 5,319.090–5,328.616 | 5,320.836 | 5,325.601 | 5,322.281–5,331.680 |
| Capture-261 | Full / 4,710,796,288 B | full | 3 | 0.000 | 0.000 | 0.728 | 54.851 | 54.256 | 54.171–54.774 | 55.849 | 55.455 | 55.263–55.840 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.010 | 0.017 | 0.056 | 0.449 | 0.445 | 0.433–0.475 | 0.914 | 0.914 | 0.908–1.021 |
| Coprime rotation | dag / 1,048,576 B / 2.000 | dag | 3 | 0.005 | 0.001 | 0.053 | 3.868 | 4.598 | 4.583–4.794 | 5.638 | 5.056 | 5.043–5.265 |
| Coprime rotation | Full / 16,777,212 B | full | 3 | 0.000 | 0.000 | 0.024 | 0.693 | 0.783 | 0.768–0.789 | 1.042 | 1.174 | 1.132–1.194 |
| Coprime rotation | rotate / 1,048,576 B / 2.000 | rotate | 3 | 0.000 | 0.000 | 0.020 | 0.285 | 0.319 | 0.319–0.331 | 0.817 | 0.719 | 0.695–0.744 |
| Coprime rotation | snapshot / 1,048,576 B / 2.000 | snapshot | 3 | 0.005 | 0.009 | 0.036 | 0.399 | 0.449 | 0.445–0.452 | 1.039 | 0.852 | 0.842–0.884 |
| Coprime rotation | reuse / 1,048,576 B / 2.000 | reuse | 3 | 0.006 | 0.015 | 0.041 | 0.511 | 0.578 | 0.578–0.580 | 1.118 | 1.005 | 0.984–1.080 |
| Disjoint copy | auto / 1,048,576 B / 2.000 | waves | 3 | 0.008 | 0.004 | 0.032 | 0.242 | 0.258 | 0.236–0.272 | 0.661 | 0.782 | 0.642–0.870 |
| Disjoint copy | dag / 1,048,576 B / 2.000 | dag | 3 | 0.005 | 0.001 | 0.057 | 6.599 | 6.596 | 6.595–6.602 | 8.508 | 7.061 | 7.040–7.064 |
| Disjoint copy | Full / 33,554,432 B | full | 3 | 0.000 | 0.000 | 0.022 | 0.708 | 0.715 | 0.700–0.731 | 1.066 | 1.072 | 1.056–1.100 |
| Disjoint copy | waves / 1,048,576 B / 2.000 | waves | 3 | 0.006 | 0.003 | 0.021 | 0.250 | 0.260 | 0.250–0.269 | 0.614 | 0.619 | 0.606–0.633 |
| Equal swap | auto / 1,048,576 B / 2.000 | dag | 3 | 0.005 | 0.001 | 0.104 | 0.932 | 1.033 | 0.979–1.039 | 1.647 | 1.546 | 1.531–1.678 |
| Equal swap | dag / 1,048,576 B / 2.000 | dag | 3 | 0.004 | 0.001 | 0.098 | 0.768 | 1.037 | 1.033–1.038 | 1.446 | 1.676 | 1.667–1.690 |
| Equal swap | Full / 134,217,728 B | full | 3 | 0.000 | 0.000 | 0.046 | 3.772 | 3.615 | 3.506–3.673 | 4.255 | 4.079 | 3.898–4.283 |
| Equal swap | rotate / 1,048,576 B / 2.000 | rotate | 3 | 0.000 | 0.000 | 0.037 | 0.695 | 0.695 | 0.694–0.718 | 1.314 | 1.201 | 1.082–1.265 |
| Equal swap | snapshot / 1,048,576 B / 2.000 | snapshot | 3 | 0.007 | 0.012 | 0.081 | 1.117 | 1.206 | 1.166–1.207 | 1.554 | 1.805 | 1.598–1.865 |
| Equal swap | reuse / 1,048,576 B / 2.000 | snapshot | 3 | 0.007 | 0.013 | 0.084 | 0.800 | 1.170 | 1.167–1.172 | 1.417 | 1.673 | 1.666–1.799 |
| Fibonacci swap | auto / 1,048,576 B / 2.000 | reuse | 3 | 0.011 | 0.028 | 0.099 | 2.344 | 2.342 | 2.341–2.383 | 2.910 | 2.945 | 2.919–2.947 |
| Fibonacci swap | dag / 1,048,576 B / 2.000 | dag | 3 | 0.011 | 0.004 | 0.092 | 57.299 | 53.638 | 49.793–58.165 | 59.530 | 54.447 | 50.601–59.092 |
| Fibonacci swap | Full / 96,631,268 B | full | 3 | 0.000 | 0.000 | 0.051 | 2.241 | 1.712 | 1.387–2.229 | 2.638 | 2.096 | 1.733–2.620 |
| Fibonacci swap | rotate / 1,048,576 B / 2.000 | rotate | 3 | 0.000 | 0.000 | 0.045 | 20.661 | 20.000 | 19.967–20.099 | 21.258 | 20.375 | 20.308–20.473 |
| Fibonacci swap | snapshot / 1,048,576 B / 2.000 | snapshot | 3 | 0.010 | 0.018 | 0.058 | 1.921 | 1.384 | 1.168–1.862 | 2.461 | 1.791 | 1.533–2.303 |
| Fibonacci swap | reuse / 1,048,576 B / 2.000 | reuse | 3 | 0.010 | 0.024 | 0.089 | 1.467 | 1.469 | 1.451–1.888 | 1.895 | 1.905 | 1.853–2.317 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | waves + Bands | 3 | 0.645 | 4.281 | 2.349 | 10.930 | 9.695 | 8.533–10.519 | 19.755 | 17.118 | 16.455–18.242 |
| Gaps 64 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.151 | 0.227 | 0.519 | 108.163 | 122.060 | 112.445–235.174 | 110.720 | 123.663 | 113.725–236.789 |
| Gaps 64 | Full / 148,443,804 B | full | 3 | 0.000 | 0.000 | 0.307 | 3.590 | 4.043 | 3.032–5.167 | 4.185 | 4.613 | 3.771–5.783 |
| Gaps 64 | waves / 1,048,576 B / 2.000 | waves | 3 | 0.140 | 6.368 | 12.369 | 37.561 | 31.515 | 30.700–42.124 | 61.684 | 54.810 | 54.115–66.080 |
| Left shift 1048576 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.043 | 0.405 | 0.400 | 0.382–0.425 | 0.878 | 0.893 | 0.854–0.985 |
| Left shift 1048576 B | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.001 | 0.089 | 5.160 | 5.165 | 5.124–5.284 | 7.426 | 5.714 | 5.631–5.789 |
| Left shift 1048576 B | Full / 68,157,440 B | full | 3 | 0.000 | 0.000 | 0.040 | 1.795 | 1.771 | 1.757–1.797 | 2.186 | 2.129 | 2.126–2.258 |
| Left shift 256 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.041 | 0.512 | 0.491 | 0.487–0.491 | 1.216 | 0.977 | 0.957–1.072 |
| Left shift 256 B | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.002 | 0.078 | 4.056 | 4.077 | 4.045–4.090 | 5.960 | 4.608 | 4.513–4.684 |
| Left shift 256 B | Full / 67,109,120 B | full | 3 | 0.000 | 0.000 | 0.039 | 1.818 | 1.847 | 1.845–1.895 | 2.400 | 2.242 | 2.217–2.314 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.008 | 0.004 | 0.038 | 1.655 | 1.647 | 1.646–1.650 | 2.475 | 2.122 | 2.119–2.128 |
| Left shift 4096 B | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.002 | 0.096 | 3.457 | 3.443 | 3.433–3.452 | 5.371 | 3.956 | 3.954–3.961 |
| Left shift 4096 B | Full / 67,112,960 B | full | 3 | 0.000 | 0.000 | 0.042 | 1.719 | 1.781 | 1.777–1.801 | 2.194 | 2.164 | 2.160–2.513 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.008 | 0.022 | 0.114 | 3.191 | 3.194 | 3.188–3.201 | 4.112 | 3.770 | 3.757–3.779 |
| Near-equal swap | dag / 1,048,576 B / 2.000 | dag | 3 | 0.008 | 0.002 | 0.091 | 47.615 | 42.874 | 42.845–50.634 | 49.905 | 43.767 | 43.419–51.227 |
| Near-equal swap | Full / 134,217,732 B | full | 3 | 0.000 | 0.000 | 0.052 | 3.571 | 3.533 | 3.504–3.577 | 4.000 | 3.919 | 3.897–4.004 |
| Near-equal swap | rotate / 1,048,576 B / 2.000 | rotate | 3 | 0.000 | 0.000 | 0.045 | 1.939 | 1.940 | 1.938–1.941 | 2.565 | 2.340 | 2.337–2.350 |
| Random 1024 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 1.143 | 17.081 | 6.987 | 44.602 | 43.433 | 43.425–44.283 | 74.474 | 69.216 | 69.131–70.087 |
| Random 1024 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.943 | 2.085 | 4.485 | 1,183.955 | 1,184.263 | 1,183.304–1,191.995 | 1,195.383 | 1,192.576 | 1,191.258–1,198.793 |
| Random 1024 | Full / 2,220,906,456 B | full | 3 | 0.000 | 0.000 | 2.680 | 77.916 | 74.575 | 74.079–77.479 | 81.078 | 77.597 | 77.568–80.774 |
| Random 16 | auto / 1,048,576 B / 2.000 | reuse | 3 | 0.041 | 0.078 | 0.186 | 1.119 | 1.120 | 1.111–1.122 | 1.771 | 1.793 | 1.734–1.837 |
| Random 16 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.018 | 0.016 | 0.104 | 42.517 | 26.457 | 22.214–31.850 | 44.804 | 26.955 | 22.716–32.722 |
| Random 16 | Full / 36,833,928 B | full | 3 | 0.000 | 0.000 | 0.108 | 2.030 | 1.077 | 0.946–1.410 | 2.723 | 1.470 | 1.301–1.898 |
| Random 16 | snapshot / 1,048,576 B / 2.000 | snapshot | 3 | 0.021 | 0.058 | 0.116 | 1.508 | 0.932 | 0.739–1.130 | 2.258 | 1.419 | 1.327–1.690 |
| Random 16 | reuse / 1,048,576 B / 2.000 | reuse | 3 | 0.021 | 0.071 | 0.102 | 1.121 | 0.638 | 0.569–0.841 | 1.794 | 1.118 | 1.094–1.379 |
| Random 256 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.226 | 2.153 | 1.545 | 12.287 | 12.311 | 12.078–12.662 | 17.269 | 16.828 | 16.354–17.196 |
| Random 256 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.201 | 0.466 | 0.740 | 302.142 | 452.883 | 302.730–475.098 | 307.023 | 455.290 | 305.108–477.317 |
| Random 256 | Full / 545,462,628 B | full | 3 | 0.000 | 0.000 | 0.746 | 19.586 | 22.286 | 21.324–26.675 | 21.806 | 23.399 | 22.425–28.114 |
| Random 64 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.071 | 0.362 | 0.303 | 2.909 | 2.889 | 2.887–2.891 | 4.447 | 4.133 | 4.102–4.174 |
| Random 64 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.056 | 0.073 | 0.243 | 81.285 | 60.033 | 54.356–73.912 | 84.229 | 61.107 | 55.630–74.772 |
| Random 64 | Full / 126,967,976 B | full | 3 | 0.000 | 0.000 | 0.254 | 2.893 | 2.988 | 2.753–3.589 | 4.199 | 3.569 | 3.340–4.204 |
| Random 64 seed 20261226 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.047 | 0.133 | 0.148 | 0.343 | 0.263 | 0.259–0.273 | 1.308 | 0.995 | 0.978–1.020 |
| Random 64 seed 20261226 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.036 | 0.045 | 0.147 | 15.314 | 13.448 | 13.365–13.451 | 17.433 | 14.114 | 13.972–14.151 |
| Random 64 seed 20261226 | Full / 5,814,388 B | full | 3 | 0.000 | 0.000 | 0.194 | 0.653 | 0.896 | 0.651–0.896 | 1.444 | 1.512 | 1.188–1.622 |
| Random 64 seed 20261227 | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.055 | 0.113 | 0.176 | 1.335 | 1.317 | 0.973–1.317 | 3.071 | 2.035 | 1.679–2.049 |
| Random 64 seed 20261227 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.035 | 0.044 | 0.150 | 12.930 | 12.987 | 12.918–13.045 | 14.974 | 13.663 | 13.654–13.756 |
| Random 64 seed 20261227 | Full / 5,650,576 B | full | 3 | 0.000 | 0.000 | 0.180 | 0.637 | 0.641 | 0.640–0.837 | 1.270 | 1.188 | 1.160–1.491 |
| Random 64 seed 512 | auto / 1,048,576 B / 2.000 | reuse + Bands | 3 | 0.050 | 0.135 | 0.152 | 0.267 | 0.258 | 0.255–0.319 | 1.368 | 1.019 | 1.011–1.064 |
| Random 64 seed 512 | dag / 1,048,576 B / 2.000 | dag | 3 | 0.036 | 0.047 | 0.323 | 13.343 | 14.144 | 13.569–14.153 | 15.351 | 14.943 | 14.354–15.072 |
| Random 64 seed 512 | Full / 5,617,308 B | full | 3 | 0.000 | 0.000 | 0.174 | 0.656 | 0.901 | 0.695–0.902 | 1.442 | 1.498 | 1.222–1.548 |
| Right shift 1048576 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.008 | 0.004 | 0.035 | 0.415 | 0.407 | 0.406–0.410 | 1.076 | 1.022 | 0.912–1.066 |
| Right shift 1048576 B | dag / 1,048,576 B / 2.000 | dag | 3 | 0.008 | 0.001 | 0.079 | 5.003 | 5.029 | 5.025–5.206 | 6.977 | 5.717 | 5.518–5.850 |
| Right shift 1048576 B | Full / 68,157,440 B | full | 3 | 0.000 | 0.000 | 0.039 | 1.807 | 1.835 | 1.809–1.899 | 2.174 | 2.258 | 2.254–2.336 |
| Right shift 256 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.009 | 0.004 | 0.040 | 0.488 | 0.486 | 0.485–0.510 | 0.977 | 0.991 | 0.956–1.001 |
| Right shift 256 B | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.002 | 0.093 | 4.131 | 4.133 | 4.122–4.332 | 6.457 | 4.787 | 4.751–4.961 |
| Right shift 256 B | Full / 67,109,120 B | full | 3 | 0.000 | 0.000 | 0.035 | 1.774 | 1.831 | 1.809–1.916 | 2.167 | 2.282 | 2.176–2.305 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.032 | 1.652 | 1.656 | 1.649–1.662 | 2.349 | 2.056 | 2.044–2.065 |
| Right shift 4096 B | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.002 | 0.082 | 3.440 | 3.442 | 3.438–3.443 | 5.424 | 3.942 | 3.942–3.946 |
| Right shift 4096 B | Full / 67,112,960 B | full | 3 | 0.000 | 0.000 | 0.044 | 1.781 | 1.831 | 1.758–1.884 | 2.155 | 2.220 | 2.138–2.361 |
| Right shift 4096 B | waves / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.043 | 1.711 | 1.689 | 1.668–1.697 | 2.103 | 2.096 | 2.092–2.098 |
| Single cycle | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.011 | 0.049 | 0.422 | 0.444 | 0.431–0.455 | 1.129 | 1.100 | 0.908–1.204 |
| Single cycle | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.002 | 0.058 | 1.980 | 1.984 | 1.975–1.991 | 3.956 | 2.470 | 2.455–2.484 |
| Single cycle | Full / 16,777,216 B | full | 3 | 0.000 | 0.000 | 0.024 | 1.181 | 1.171 | 1.171–1.210 | 1.587 | 1.574 | 1.571–1.609 |
| Single cycle | rotate / 1,048,576 B / 2.000 | rotate | 3 | 0.000 | 0.000 | 0.023 | 0.260 | 0.260 | 0.260–0.262 | 0.836 | 0.674 | 0.662–0.680 |
| Skew swap | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.012 | 0.059 | 1.061 | 1.113 | 1.062–1.118 | 1.576 | 1.575 | 1.490–1.641 |
| Skew swap | dag / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.002 | 0.089 | 4.028 | 3.992 | 3.984–4.028 | 6.004 | 4.544 | 4.479–4.545 |
| Skew swap | Full / 67,108,868 B | full | 3 | 0.000 | 0.000 | 0.048 | 4.474 | 4.541 | 4.479–4.618 | 4.868 | 4.992 | 4.866–4.994 |
| Skew swap | rotate / 1,048,576 B / 2.000 | rotate | 3 | 0.000 | 0.000 | 0.041 | 0.780 | 0.777 | 0.775–0.778 | 1.323 | 1.164 | 1.152–1.172 |
| Three blocks | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.010 | 0.025 | 0.068 | 2.188 | 2.195 | 2.174–2.272 | 2.805 | 2.825 | 2.823–2.838 |
| Three blocks | dag / 1,048,576 B / 2.000 | dag | 3 | 0.008 | 0.002 | 0.092 | 39.226 | 42.648 | 40.753–44.245 | 41.301 | 43.296 | 41.345–45.233 |
| Three blocks | Full / 123,033,016 B | full | 3 | 0.000 | 0.000 | 0.050 | 4.337 | 4.286 | 4.282–4.321 | 4.726 | 4.711 | 4.683–4.739 |
| Three blocks | snapshot / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.018 | 0.062 | 2.226 | 2.235 | 2.230–2.254 | 2.673 | 2.709 | 2.672–2.806 |
| Three blocks | reuse / 1,048,576 B / 2.000 | reuse | 3 | 0.008 | 0.026 | 0.106 | 3.041 | 3.034 | 3.025–3.043 | 3.744 | 3.553 | 3.522–3.798 |

</details>

<details>
<summary>Arc A770 host timing ranges (ms)</summary>

| Layout | Profile / grant / WA limit | Plan first | Plan min–max | Schedule first | Schedule min–max | Record first | Record min–max |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | auto / 1,048,576 B / 2.000 | 0.525 | 0.804–0.821 | 4.812 | 4.675–5.149 | 2.005 | 1.756–1.782 |
| Aligned 1024 | dag / 1,048,576 B / 2.000 | 1.172 | 0.350–0.371 | 0.212 | 0.211–0.217 | 2.989 | 0.572–0.918 |
| Aligned 1024 | Full / 96,165,888 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 2.104 | 2.191–2.207 |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | 0.119 | 0.101–0.106 | 0.772 | 0.687–0.814 | 0.720 | 0.478–0.499 |
| Aligned 256 seed 20261226 | dag / 1,048,576 B / 2.000 | 0.245 | 0.082–0.095 | 0.034 | 0.037–0.038 | 1.516 | 0.176–0.193 |
| Aligned 256 seed 20261226 | Full / 22,925,312 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.552 | 0.553–0.572 |
| Aligned 256 seed 20261227 | auto / 1,048,576 B / 2.000 | 0.252 | 0.087–0.097 | 1.118 | 0.662–0.667 | 0.616 | 0.443–0.468 |
| Aligned 256 seed 20261227 | dag / 1,048,576 B / 2.000 | 0.112 | 0.081–0.106 | 0.034 | 0.033–0.034 | 0.758 | 0.175–0.183 |
| Aligned 256 seed 20261227 | Full / 22,282,240 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.577 | 0.554–0.573 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | 0.297 | 0.089–0.098 | 1.110 | 0.665–0.713 | 0.886 | 0.484–0.496 |
| Aligned 256 seed 512 | dag / 1,048,576 B / 2.000 | 0.122 | 0.086–0.090 | 0.037 | 0.037–0.041 | 0.784 | 0.191–0.209 |
| Aligned 256 seed 512 | Full / 22,892,544 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.562 | 0.544–0.567 |
| Capture-109 | auto / 1,048,576 B / 2.000 | 0.373 | 0.170–0.180 | 0.316 | 0.313–0.322 | 0.535 | 0.461–0.480 |
| Capture-109 | dag / 1,048,576 B / 2.000 | 0.803 | 0.164–0.186 | 0.284 | 0.278–0.292 | 2.212 | 0.617–1.022 |
| Capture-109 | Full / 4,684,786,160 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.428 | 0.417–0.420 |
| Capture-254 | auto / 1,048,576 B / 2.000 | 0.486 | 0.324–0.337 | 0.592 | 0.584–0.592 | 0.935 | 0.840–0.849 |
| Capture-254 | dag / 1,048,576 B / 2.000 | 1.564 | 0.325–1.415 | 0.452 | 0.444–0.451 | 2.917 | 3.534–3.720 |
| Capture-254 | Full / 4,700,110,720 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.693 | 0.688–0.691 |
| Capture-261 | auto / 1,048,576 B / 2.000 | 1.560 | 0.394–0.604 | 0.465 | 0.496–0.555 | 0.824 | 0.656–0.694 |
| Capture-261 | dag / 1,048,576 B / 2.000 | 0.489 | 0.325–0.637 | 0.459 | 0.457–0.460 | 2.802 | 1.971–2.219 |
| Capture-261 | Full / 4,710,796,288 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.719 | 0.728–0.739 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 0.009 | 0.009–0.010 | 0.015 | 0.017–0.018 | 0.048 | 0.054–0.059 |
| Coprime rotation | dag / 1,048,576 B / 2.000 | 0.005 | 0.005–0.005 | 0.001 | 0.001–0.001 | 1.024 | 0.052–0.053 |
| Coprime rotation | Full / 16,777,212 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.025 | 0.024–0.024 |
| Coprime rotation | rotate / 1,048,576 B / 2.000 | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.170 | 0.020–0.021 |
| Coprime rotation | snapshot / 1,048,576 B / 2.000 | 0.017 | 0.005–0.005 | 0.010 | 0.008–0.009 | 0.217 | 0.036–0.042 |
| Coprime rotation | reuse / 1,048,576 B / 2.000 | 0.007 | 0.006–0.007 | 0.016 | 0.014–0.017 | 0.261 | 0.041–0.048 |
| Disjoint copy | auto / 1,048,576 B / 2.000 | 0.010 | 0.007–0.008 | 0.011 | 0.004–0.004 | 0.039 | 0.030–0.032 |
| Disjoint copy | dag / 1,048,576 B / 2.000 | 0.015 | 0.005–0.005 | 0.001 | 0.000–0.001 | 1.093 | 0.055–0.061 |
| Disjoint copy | Full / 33,554,432 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.027 | 0.022–0.023 |
| Disjoint copy | waves / 1,048,576 B / 2.000 | 0.006 | 0.005–0.007 | 0.004 | 0.003–0.003 | 0.021 | 0.021–0.024 |
| Equal swap | auto / 1,048,576 B / 2.000 | 0.011 | 0.004–0.007 | 0.001 | 0.001–0.002 | 0.284 | 0.072–0.119 |
| Equal swap | dag / 1,048,576 B / 2.000 | 0.013 | 0.004–0.008 | 0.001 | 0.001–0.001 | 0.137 | 0.091–0.108 |
| Equal swap | Full / 134,217,728 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.043 | 0.040–0.047 |
| Equal swap | rotate / 1,048,576 B / 2.000 | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.199 | 0.037–0.045 |
| Equal swap | snapshot / 1,048,576 B / 2.000 | 0.007 | 0.007–0.009 | 0.011 | 0.011–0.012 | 0.071 | 0.076–0.096 |
| Equal swap | reuse / 1,048,576 B / 2.000 | 0.017 | 0.004–0.010 | 0.015 | 0.012–0.017 | 0.315 | 0.083–0.127 |
| Fibonacci swap | auto / 1,048,576 B / 2.000 | 0.012 | 0.010–0.014 | 0.030 | 0.028–0.029 | 0.099 | 0.096–0.106 |
| Fibonacci swap | dag / 1,048,576 B / 2.000 | 0.010 | 0.010–0.011 | 0.004 | 0.004–0.004 | 1.145 | 0.091–0.094 |
| Fibonacci swap | Full / 96,631,268 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.049 | 0.049–0.052 |
| Fibonacci swap | rotate / 1,048,576 B / 2.000 | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.207 | 0.043–0.045 |
| Fibonacci swap | snapshot / 1,048,576 B / 2.000 | 0.011 | 0.010–0.010 | 0.018 | 0.018–0.018 | 0.156 | 0.057–0.066 |
| Fibonacci swap | reuse / 1,048,576 B / 2.000 | 0.010 | 0.009–0.011 | 0.025 | 0.024–0.025 | 0.085 | 0.086–0.093 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 0.774 | 0.181–0.727 | 4.188 | 4.237–4.316 | 2.652 | 2.269–2.457 |
| Gaps 64 | dag / 1,048,576 B / 2.000 | 0.153 | 0.139–0.195 | 0.245 | 0.227–0.257 | 1.451 | 0.492–0.584 |
| Gaps 64 | Full / 148,443,804 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.306 | 0.272–0.330 |
| Gaps 64 | waves / 1,048,576 B / 2.000 | 0.150 | 0.140–0.144 | 6.361 | 6.367–6.374 | 12.860 | 12.271–12.554 |
| Left shift 1048576 B | auto / 1,048,576 B / 2.000 | 0.009 | 0.007–0.008 | 0.004 | 0.004–0.004 | 0.034 | 0.033–0.046 |
| Left shift 1048576 B | dag / 1,048,576 B / 2.000 | 0.022 | 0.007–0.007 | 0.002 | 0.001–0.001 | 1.201 | 0.083–0.108 |
| Left shift 1048576 B | Full / 68,157,440 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.040 | 0.039–0.043 |
| Left shift 256 B | auto / 1,048,576 B / 2.000 | 0.020 | 0.007–0.009 | 0.008 | 0.003–0.005 | 0.287 | 0.035–0.047 |
| Left shift 256 B | dag / 1,048,576 B / 2.000 | 0.007 | 0.007–0.007 | 0.002 | 0.002–0.002 | 1.090 | 0.076–0.083 |
| Left shift 256 B | Full / 67,109,120 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.052 | 0.037–0.042 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 0.010 | 0.008–0.008 | 0.003 | 0.004–0.004 | 0.261 | 0.034–0.038 |
| Left shift 4096 B | dag / 1,048,576 B / 2.000 | 0.007 | 0.007–0.008 | 0.002 | 0.002–0.002 | 1.071 | 0.081–0.096 |
| Left shift 4096 B | Full / 67,112,960 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.054 | 0.040–0.045 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | 0.017 | 0.008–0.009 | 0.021 | 0.021–0.022 | 0.267 | 0.111–0.123 |
| Near-equal swap | dag / 1,048,576 B / 2.000 | 0.017 | 0.007–0.008 | 0.002 | 0.002–0.002 | 1.081 | 0.089–0.097 |
| Near-equal swap | Full / 134,217,732 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.049 | 0.050–0.056 |
| Near-equal swap | rotate / 1,048,576 B / 2.000 | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.267 | 0.045–0.046 |
| Random 1024 | auto / 1,048,576 B / 2.000 | 3.993 | 1.065–1.246 | 18.447 | 17.007–17.106 | 6.968 | 6.973–7.018 |
| Random 1024 | dag / 1,048,576 B / 2.000 | 1.814 | 0.940–1.277 | 1.905 | 1.893–2.086 | 6.639 | 3.071–4.551 |
| Random 1024 | Full / 2,220,906,456 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 2.797 | 2.677–3.169 |
| Random 16 | auto / 1,048,576 B / 2.000 | 0.028 | 0.025–0.043 | 0.074 | 0.068–0.079 | 0.116 | 0.098–0.199 |
| Random 16 | dag / 1,048,576 B / 2.000 | 0.017 | 0.017–0.030 | 0.017 | 0.016–0.016 | 1.076 | 0.089–0.106 |
| Random 16 | Full / 36,833,928 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.108 | 0.090–0.131 |
| Random 16 | snapshot / 1,048,576 B / 2.000 | 0.059 | 0.020–0.022 | 0.080 | 0.057–0.066 | 0.246 | 0.105–0.131 |
| Random 16 | reuse / 1,048,576 B / 2.000 | 0.022 | 0.019–0.022 | 0.072 | 0.071–0.072 | 0.214 | 0.090–0.117 |
| Random 256 | auto / 1,048,576 B / 2.000 | 0.336 | 0.209–0.287 | 2.283 | 2.057–2.188 | 1.810 | 1.531–1.552 |
| Random 256 | dag / 1,048,576 B / 2.000 | 0.929 | 0.200–0.205 | 0.473 | 0.464–0.468 | 2.596 | 0.702–0.749 |
| Random 256 | Full / 545,462,628 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.776 | 0.740–0.747 |
| Random 64 | auto / 1,048,576 B / 2.000 | 0.088 | 0.059–0.092 | 0.375 | 0.343–0.381 | 0.398 | 0.301–0.317 |
| Random 64 | dag / 1,048,576 B / 2.000 | 0.238 | 0.056–0.058 | 0.073 | 0.073–0.074 | 1.516 | 0.239–0.243 |
| Random 64 | Full / 126,967,976 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.314 | 0.250–0.258 |
| Random 64 seed 20261226 | auto / 1,048,576 B / 2.000 | 0.191 | 0.045–0.048 | 0.199 | 0.131–0.133 | 0.244 | 0.130–0.150 |
| Random 64 seed 20261226 | dag / 1,048,576 B / 2.000 | 0.058 | 0.034–0.059 | 0.045 | 0.045–0.045 | 1.076 | 0.145–0.150 |
| Random 64 seed 20261226 | Full / 5,814,388 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.199 | 0.190–0.196 |
| Random 64 seed 20261227 | auto / 1,048,576 B / 2.000 | 0.198 | 0.054–0.056 | 0.126 | 0.112–0.115 | 0.344 | 0.172–0.178 |
| Random 64 seed 20261227 | dag / 1,048,576 B / 2.000 | 0.056 | 0.034–0.057 | 0.044 | 0.044–0.044 | 1.073 | 0.146–0.160 |
| Random 64 seed 20261227 | Full / 5,650,576 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.180 | 0.175–0.193 |
| Random 64 seed 512 | auto / 1,048,576 B / 2.000 | 0.205 | 0.049–0.054 | 0.180 | 0.134–0.138 | 0.306 | 0.150–0.155 |
| Random 64 seed 512 | dag / 1,048,576 B / 2.000 | 0.051 | 0.035–0.058 | 0.047 | 0.047–0.048 | 1.063 | 0.319–0.333 |
| Random 64 seed 512 | Full / 5,617,308 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.215 | 0.172–0.178 |
| Right shift 1048576 B | auto / 1,048,576 B / 2.000 | 0.010 | 0.008–0.008 | 0.012 | 0.003–0.004 | 0.253 | 0.035–0.037 |
| Right shift 1048576 B | dag / 1,048,576 B / 2.000 | 0.009 | 0.005–0.008 | 0.001 | 0.001–0.002 | 1.160 | 0.069–0.082 |
| Right shift 1048576 B | Full / 68,157,440 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.041 | 0.037–0.055 |
| Right shift 256 B | auto / 1,048,576 B / 2.000 | 0.009 | 0.008–0.009 | 0.004 | 0.003–0.004 | 0.044 | 0.039–0.045 |
| Right shift 256 B | dag / 1,048,576 B / 2.000 | 0.015 | 0.007–0.009 | 0.001 | 0.002–0.002 | 1.178 | 0.070–0.116 |
| Right shift 256 B | Full / 67,109,120 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.035 | 0.032–0.045 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 0.020 | 0.007–0.008 | 0.008 | 0.004–0.004 | 0.293 | 0.032–0.037 |
| Right shift 4096 B | dag / 1,048,576 B / 2.000 | 0.024 | 0.007–0.008 | 0.002 | 0.002–0.002 | 1.128 | 0.079–0.086 |
| Right shift 4096 B | Full / 67,112,960 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.043 | 0.039–0.048 |
| Right shift 4096 B | waves / 1,048,576 B / 2.000 | 0.007 | 0.007–0.007 | 0.004 | 0.004–0.004 | 0.040 | 0.042–0.044 |
| Single cycle | auto / 1,048,576 B / 2.000 | 0.020 | 0.007–0.009 | 0.012 | 0.011–0.012 | 0.288 | 0.046–0.049 |
| Single cycle | dag / 1,048,576 B / 2.000 | 0.022 | 0.006–0.008 | 0.002 | 0.002–0.002 | 1.083 | 0.055–0.062 |
| Single cycle | Full / 16,777,216 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.028 | 0.024–0.028 |
| Single cycle | rotate / 1,048,576 B / 2.000 | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.178 | 0.022–0.024 |
| Skew swap | auto / 1,048,576 B / 2.000 | 0.004 | 0.008–0.009 | 0.008 | 0.011–0.013 | 0.045 | 0.043–0.064 |
| Skew swap | dag / 1,048,576 B / 2.000 | 0.025 | 0.007–0.007 | 0.002 | 0.002–0.002 | 1.147 | 0.075–0.090 |
| Skew swap | Full / 67,108,868 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.049 | 0.042–0.049 |
| Skew swap | rotate / 1,048,576 B / 2.000 | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.188 | 0.030–0.044 |
| Three blocks | auto / 1,048,576 B / 2.000 | 0.011 | 0.009–0.010 | 0.025 | 0.025–0.025 | 0.229 | 0.064–0.068 |
| Three blocks | dag / 1,048,576 B / 2.000 | 0.012 | 0.008–0.010 | 0.002 | 0.002–0.002 | 1.244 | 0.087–0.098 |
| Three blocks | Full / 123,033,016 B | 0.000 | 0.000–0.000 | 0.000 | 0.000–0.000 | 0.052 | 0.050–0.052 |
| Three blocks | snapshot / 1,048,576 B / 2.000 | 0.008 | 0.008–0.009 | 0.017 | 0.017–0.018 | 0.064 | 0.060–0.062 |
| Three blocks | reuse / 1,048,576 B / 2.000 | 0.009 | 0.008–0.009 | 0.027 | 0.026–0.026 | 0.310 | 0.106–0.112 |

</details>

<details>
<summary>Arc A770 traffic and scratch</summary>

| Layout | Profile / grant / WA limit | Route | Reason / fallback | Moved B | Managed B | Scratch writes B | Peak scratch B | Managed WA | Total WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | auto / 1,048,576 B / 2.000 | reuse | reuse | 96,165,888 | 126,603,264 | 1,040,384 | 1,028,096 | 1.316509 | 1.327328 |
| Aligned 1024 | dag / 1,048,576 B / 2.000 | dag | dag | 96,165,888 | 96,165,888 | 1,048,576 | 1,048,576 | 1.000000 | 1.010904 |
| Aligned 1024 | Full / 96,165,888 B | full | — | 96,165,888 | 96,165,888 | 96,165,888 | 96,165,888 | 1.000000 | 2.000000 |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | reuse | reuse | 22,925,312 | 29,597,696 | 1,048,576 | 1,048,576 | 1.291049 | 1.336788 |
| Aligned 256 seed 20261226 | dag / 1,048,576 B / 2.000 | dag | dag | 22,925,312 | 22,925,312 | 991,232 | 991,232 | 1.000000 | 1.043237 |
| Aligned 256 seed 20261226 | Full / 22,925,312 B | full | — | 22,925,312 | 22,925,312 | 22,925,312 | 22,925,312 | 1.000000 | 2.000000 |
| Aligned 256 seed 20261227 | auto / 1,048,576 B / 2.000 | reuse | reuse | 22,282,240 | 29,573,120 | 1,040,384 | 1,040,384 | 1.327206 | 1.373897 |
| Aligned 256 seed 20261227 | dag / 1,048,576 B / 2.000 | dag | dag | 22,282,240 | 22,282,240 | 1,019,904 | 1,019,904 | 1.000000 | 1.045772 |
| Aligned 256 seed 20261227 | Full / 22,282,240 B | full | — | 22,282,240 | 22,282,240 | 22,282,240 | 22,282,240 | 1.000000 | 2.000000 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | reuse | reuse | 22,892,544 | 28,733,440 | 1,052,672 | 1,040,384 | 1.255144 | 1.301127 |
| Aligned 256 seed 512 | dag / 1,048,576 B / 2.000 | dag | dag | 22,892,544 | 22,892,544 | 1,040,384 | 1,040,384 | 1.000000 | 1.045446 |
| Aligned 256 seed 512 | Full / 22,892,544 B | full | — | 22,892,544 | 22,892,544 | 22,892,544 | 22,892,544 | 1.000000 | 2.000000 |
| Capture-109 | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 4,072,341,504 | 4,072,341,504 | 0 | 0 | 1.000000 | 1.000000 |
| Capture-109 | dag / 1,048,576 B / 2.000 | dag | dag | 4,072,341,504 | 4,072,341,504 | 996,608 | 996,608 | 1.000000 | 1.000245 |
| Capture-109 | Full / 4,684,786,160 B | full | — | 4,072,341,504 | 4,072,341,504 | 4,684,786,160 | 4,684,786,160 | 1.000000 | 2.150391 |
| Capture-254 | auto / 1,048,576 B / 2.000 | waves | bounded_open_paths | 4,023,140,352 | 4,023,140,352 | 0 | 0 | 1.000000 | 1.000000 |
| Capture-254 | dag / 1,048,576 B / 2.000 | dag | dag | 4,023,140,352 | 4,023,140,352 | 670,216 | 670,216 | 1.000000 | 1.000167 |
| Capture-254 | Full / 4,700,110,720 B | full | — | 4,023,140,352 | 4,023,140,352 | 4,700,110,720 | 4,700,110,720 | 1.000000 | 2.168269 |
| Capture-261 | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 4,027,624,448 | 4,027,624,448 | 0 | 0 | 1.000000 | 1.000000 |
| Capture-261 | dag / 1,048,576 B / 2.000 | dag | dag | 4,027,624,448 | 4,027,624,448 | 920,224 | 920,224 | 1.000000 | 1.000228 |
| Capture-261 | Full / 4,710,796,288 B | full | — | 4,027,624,448 | 4,027,624,448 | 4,710,796,288 | 4,710,796,288 | 1.000000 | 2.169622 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 16,777,212 | 16,777,212 | 8,388,608 | 1,048,576 | 1.000000 | 1.500000 |
| Coprime rotation | dag / 1,048,576 B / 2.000 | dag | dag | 16,777,212 | 16,777,212 | 1,048,576 | 1,048,576 | 1.000000 | 1.062500 |
| Coprime rotation | Full / 16,777,212 B | full | — | 16,777,212 | 16,777,212 | 16,777,212 | 16,777,212 | 1.000000 | 2.000000 |
| Coprime rotation | rotate / 1,048,576 B / 2.000 | rotate | — | 16,777,212 | 16,777,212 | 8,196 | 8,196 | 1.000000 | 1.000489 |
| Coprime rotation | snapshot / 1,048,576 B / 2.000 | snapshot | snapshot | 16,777,212 | 16,777,212 | 8,388,608 | 1,048,576 | 1.000000 | 1.500000 |
| Coprime rotation | reuse / 1,048,576 B / 2.000 | reuse | reuse | 16,777,212 | 18,874,364 | 9,433,344 | 1,044,740 | 1.125000 | 1.687271 |
| Disjoint copy | auto / 1,048,576 B / 2.000 | waves | bounded_open_paths | 16,777,216 | 16,777,216 | 0 | 0 | 1.000000 | 1.000000 |
| Disjoint copy | dag / 1,048,576 B / 2.000 | dag | dag | 16,777,216 | 16,777,216 | 0 | 0 | 1.000000 | 1.000000 |
| Disjoint copy | Full / 33,554,432 B | full | — | 16,777,216 | 16,777,216 | 33,554,432 | 33,554,432 | 1.000000 | 3.000000 |
| Disjoint copy | waves / 1,048,576 B / 2.000 | waves | bounded_open_paths | 16,777,216 | 16,777,216 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | auto / 1,048,576 B / 2.000 | dag | closed_only | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | dag / 1,048,576 B / 2.000 | dag | dag | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | Full / 134,217,728 B | full | — | 134,217,728 | 134,217,728 | 134,217,728 | 134,217,728 | 1.000000 | 2.000000 |
| Equal swap | rotate / 1,048,576 B / 2.000 | rotate | — | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | snapshot / 1,048,576 B / 2.000 | snapshot | snapshot | 134,217,728 | 134,217,728 | 67,108,864 | 1,048,576 | 1.000000 | 1.500000 |
| Equal swap | reuse / 1,048,576 B / 2.000 | snapshot | snapshot | 134,217,728 | 134,217,728 | 67,108,864 | 1,015,808 | 1.000000 | 1.500000 |
| Fibonacci swap | auto / 1,048,576 B / 2.000 | reuse | reuse | 96,631,268 | 126,884,808 | 31,039,212 | 1,024,988 | 1.313082 | 1.634295 |
| Fibonacci swap | dag / 1,048,576 B / 2.000 | dag | dag | 96,631,268 | 96,631,268 | 1,039,048 | 1,039,048 | 1.000000 | 1.010753 |
| Fibonacci swap | Full / 96,631,268 B | full | — | 96,631,268 | 96,631,268 | 96,631,268 | 96,631,268 | 1.000000 | 2.000000 |
| Fibonacci swap | rotate / 1,048,576 B / 2.000 | rotate | — | 96,631,268 | 96,631,268 | 47,208 | 47,208 | 1.000000 | 1.000489 |
| Fibonacci swap | snapshot / 1,048,576 B / 2.000 | snapshot | snapshot | 96,631,268 | 96,631,268 | 785,672 | 785,672 | 1.000000 | 1.008131 |
| Fibonacci swap | reuse / 1,048,576 B / 2.000 | reuse | reuse | 96,631,268 | 126,884,808 | 31,039,212 | 1,024,988 | 1.313082 | 1.634295 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | dag / 1,048,576 B / 2.000 | dag | dag | 146,407,780 | 146,407,780 | 1,022,988 | 1,022,988 | 1.000000 | 1.006987 |
| Gaps 64 | Full / 148,443,804 B | full | — | 146,407,780 | 146,407,780 | 148,443,804 | 148,443,804 | 1.000000 | 2.013907 |
| Gaps 64 | waves / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Left shift 1048576 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Left shift 1048576 B | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Left shift 1048576 B | Full / 68,157,440 B | full | — | 67,108,864 | 67,108,864 | 68,157,440 | 68,157,440 | 1.000000 | 2.015625 |
| Left shift 256 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,320 | 1,048,320 | 1.000000 | 1.015621 |
| Left shift 256 B | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,864 | 67,108,864 | 1,048,320 | 1,048,320 | 1.000000 | 1.015621 |
| Left shift 256 B | Full / 67,109,120 B | full | — | 67,108,864 | 67,108,864 | 67,109,120 | 67,109,120 | 1.000000 | 2.000004 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Left shift 4096 B | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,864 | 67,108,864 | 1,044,480 | 1,044,480 | 1.000000 | 1.015564 |
| Left shift 4096 B | Full / 67,112,960 B | full | — | 67,108,864 | 67,108,864 | 67,112,960 | 67,112,960 | 1.000000 | 2.000061 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 134,217,732 | 134,217,732 | 67,108,868 | 1,048,576 | 1.000000 | 1.500000 |
| Near-equal swap | dag / 1,048,576 B / 2.000 | dag | dag | 134,217,732 | 134,217,732 | 1,040,448 | 1,040,448 | 1.000000 | 1.007752 |
| Near-equal swap | Full / 134,217,732 B | full | — | 134,217,732 | 134,217,732 | 134,217,732 | 134,217,732 | 1.000000 | 2.000000 |
| Near-equal swap | rotate / 1,048,576 B / 2.000 | rotate | — | 134,217,732 | 134,217,732 | 65,572 | 65,572 | 1.000000 | 1.000489 |
| Random 1024 | auto / 1,048,576 B / 2.000 | reuse | reuse | 2,220,906,456 | 2,732,926,944 | 916,640 | 916,640 | 1.230546 | 1.230958 |
| Random 1024 | dag / 1,048,576 B / 2.000 | dag | dag | 2,220,906,456 | 2,220,906,456 | 1,048,108 | 1,048,108 | 1.000000 | 1.000472 |
| Random 1024 | Full / 2,220,906,456 B | full | — | 2,220,906,456 | 2,220,906,456 | 2,220,906,456 | 2,220,906,456 | 1.000000 | 2.000000 |
| Random 16 | auto / 1,048,576 B / 2.000 | reuse | reuse | 36,833,928 | 43,992,712 | 8,095,232 | 1,039,584 | 1.194353 | 1.414129 |
| Random 16 | dag / 1,048,576 B / 2.000 | dag | dag | 36,833,928 | 36,833,928 | 1,023,172 | 1,023,172 | 1.000000 | 1.027778 |
| Random 16 | Full / 36,833,928 B | full | — | 36,833,928 | 36,833,928 | 36,833,928 | 36,833,928 | 1.000000 | 2.000000 |
| Random 16 | snapshot / 1,048,576 B / 2.000 | snapshot | snapshot | 36,833,928 | 36,833,928 | 1,045,228 | 1,045,228 | 1.000000 | 1.028377 |
| Random 16 | reuse / 1,048,576 B / 2.000 | reuse | reuse | 36,833,928 | 43,992,712 | 8,095,232 | 1,039,584 | 1.194353 | 1.414129 |
| Random 256 | auto / 1,048,576 B / 2.000 | reuse | reuse | 545,462,628 | 665,069,244 | 923,200 | 917,456 | 1.219276 | 1.220968 |
| Random 256 | dag / 1,048,576 B / 2.000 | dag | dag | 545,462,628 | 545,462,628 | 1,046,968 | 1,046,968 | 1.000000 | 1.001919 |
| Random 256 | Full / 545,462,628 B | full | — | 545,462,628 | 545,462,628 | 545,462,628 | 545,462,628 | 1.000000 | 2.000000 |
| Random 64 | auto / 1,048,576 B / 2.000 | reuse | reuse | 126,967,976 | 156,551,756 | 2,385,244 | 1,013,728 | 1.233002 | 1.251788 |
| Random 64 | dag / 1,048,576 B / 2.000 | dag | dag | 126,967,976 | 126,967,976 | 1,040,760 | 1,040,760 | 1.000000 | 1.008197 |
| Random 64 | Full / 126,967,976 B | full | — | 126,967,976 | 126,967,976 | 126,967,976 | 126,967,976 | 1.000000 | 2.000000 |
| Random 64 seed 20261226 | auto / 1,048,576 B / 2.000 | reuse | reuse | 5,814,388 | 7,380,588 | 1,043,916 | 1,043,916 | 1.269366 | 1.448906 |
| Random 64 seed 20261226 | dag / 1,048,576 B / 2.000 | dag | dag | 5,814,388 | 5,814,388 | 969,100 | 969,100 | 1.000000 | 1.166673 |
| Random 64 seed 20261226 | Full / 5,814,388 B | full | — | 5,814,388 | 5,814,388 | 5,814,388 | 5,814,388 | 1.000000 | 2.000000 |
| Random 64 seed 20261227 | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 5,650,576 | 5,650,576 | 1,041,632 | 1,041,632 | 1.000000 | 1.184341 |
| Random 64 seed 20261227 | dag / 1,048,576 B / 2.000 | dag | dag | 5,650,576 | 5,650,576 | 941,776 | 941,776 | 1.000000 | 1.166669 |
| Random 64 seed 20261227 | Full / 5,650,576 B | full | — | 5,650,576 | 5,650,576 | 5,650,576 | 5,650,576 | 1.000000 | 2.000000 |
| Random 64 seed 512 | auto / 1,048,576 B / 2.000 | reuse | reuse | 5,617,308 | 6,940,524 | 1,046,228 | 1,046,228 | 1.235561 | 1.421811 |
| Random 64 seed 512 | dag / 1,048,576 B / 2.000 | dag | dag | 5,617,308 | 5,617,308 | 936,224 | 936,224 | 1.000000 | 1.166668 |
| Random 64 seed 512 | Full / 5,617,308 B | full | — | 5,617,308 | 5,617,308 | 5,617,308 | 5,617,308 | 1.000000 | 2.000000 |
| Right shift 1048576 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Right shift 1048576 B | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Right shift 1048576 B | Full / 68,157,440 B | full | — | 67,108,864 | 67,108,864 | 68,157,440 | 68,157,440 | 1.000000 | 2.015625 |
| Right shift 256 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,320 | 1,048,320 | 1.000000 | 1.015621 |
| Right shift 256 B | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,864 | 67,108,864 | 1,048,320 | 1,048,320 | 1.000000 | 1.015621 |
| Right shift 256 B | Full / 67,109,120 B | full | — | 67,108,864 | 67,108,864 | 67,109,120 | 67,109,120 | 1.000000 | 2.000004 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Right shift 4096 B | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,864 | 67,108,864 | 1,044,480 | 1,044,480 | 1.000000 | 1.015564 |
| Right shift 4096 B | Full / 67,112,960 B | full | — | 67,108,864 | 67,108,864 | 67,112,960 | 67,112,960 | 1.000000 | 2.000061 |
| Right shift 4096 B | waves / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Single cycle | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 16,777,216 | 16,777,216 | 1,048,324 | 1,048,324 | 1.000000 | 1.062485 |
| Single cycle | dag / 1,048,576 B / 2.000 | dag | dag | 16,777,216 | 16,777,216 | 1,048,576 | 1,048,576 | 1.000000 | 1.062500 |
| Single cycle | Full / 16,777,216 B | full | — | 16,777,216 | 16,777,216 | 16,777,216 | 16,777,216 | 1.000000 | 2.000000 |
| Single cycle | rotate / 1,048,576 B / 2.000 | rotate | — | 16,777,216 | 16,777,216 | 8,200 | 8,200 | 1.000000 | 1.000489 |
| Skew swap | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 67,108,868 | 67,108,868 | 1,048,324 | 1,048,324 | 1.000000 | 1.015621 |
| Skew swap | dag / 1,048,576 B / 2.000 | dag | dag | 67,108,868 | 67,108,868 | 1,032,448 | 1,032,448 | 1.000000 | 1.015385 |
| Skew swap | Full / 67,108,868 B | full | — | 67,108,868 | 67,108,868 | 67,108,868 | 67,108,868 | 1.000000 | 2.000000 |
| Skew swap | rotate / 1,048,576 B / 2.000 | rotate | — | 67,108,868 | 67,108,868 | 32,788 | 32,788 | 1.000000 | 1.000489 |
| Three blocks | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |
| Three blocks | dag / 1,048,576 B / 2.000 | dag | dag | 123,033,016 | 123,033,016 | 1,042,656 | 1,042,656 | 1.000000 | 1.008475 |
| Three blocks | Full / 123,033,016 B | full | — | 123,033,016 | 123,033,016 | 123,033,016 | 123,033,016 | 1.000000 | 2.000000 |
| Three blocks | snapshot / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |
| Three blocks | reuse / 1,048,576 B / 2.000 | reuse | reuse | 123,033,016 | 153,791,272 | 34,576,592 | 1,021,604 | 1.250000 | 1.531035 |

</details>

<details>
<summary>Arc A770 movement commands</summary>

| Layout | Profile / grant / WA limit | Logical transfers | Move cmds | Copy cmds | Copy regions | Dispatches | Barriers | Command bound | Chains | Waves |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 1024 | auto / 1,048,576 B / 2.000 | 12,362 | 18 | 0 | 0 | 18 | 20 | 2,244 | 0 | 0 |
| Aligned 1024 | dag / 1,048,576 B / 2.000 | 24,303,616 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Aligned 1024 | Full / 96,165,888 B | 1,024 | 1,024 | 1,024 | 1,673 | 0 | 3 | 0 | 0 | 0 |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | 2,917 | 7 | 0 | 0 | 7 | 9 | 656 | 0 | 0 |
| Aligned 256 seed 20261226 | dag / 1,048,576 B / 2.000 | 5,979,136 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Aligned 256 seed 20261226 | Full / 22,925,312 B | 256 | 256 | 256 | 406 | 0 | 3 | 0 | 0 | 0 |
| Aligned 256 seed 20261227 | auto / 1,048,576 B / 2.000 | 2,691 | 4 | 0 | 0 | 4 | 5 | 672 | 0 | 0 |
| Aligned 256 seed 20261227 | dag / 1,048,576 B / 2.000 | 5,825,536 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Aligned 256 seed 20261227 | Full / 22,282,240 B | 255 | 255 | 255 | 407 | 0 | 3 | 0 | 0 | 0 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | 3,043 | 7 | 0 | 0 | 7 | 8 | 625 | 0 | 0 |
| Aligned 256 seed 512 | dag / 1,048,576 B / 2.000 | 5,983,232 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Aligned 256 seed 512 | Full / 22,892,544 B | 256 | 256 | 256 | 405 | 0 | 3 | 0 | 0 | 0 |
| Capture-109 | auto / 1,048,576 B / 2.000 | 1,802 | 144 | 0 | 0 | 144 | 145 | 1,802 | 0 | 142 |
| Capture-109 | dag / 1,048,576 B / 2.000 | 1,018,334,528 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Capture-109 | Full / 4,684,786,160 B | 112 | 112 | 112 | 219 | 0 | 3 | 0 | 0 | 0 |
| Capture-254 | auto / 1,048,576 B / 2.000 | 3,132 | 74 | 0 | 0 | 74 | 75 | 3,132 | 0 | 74 |
| Capture-254 | dag / 1,048,576 B / 2.000 | 1,005,952,642 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Capture-254 | Full / 4,700,110,720 B | 258 | 258 | 258 | 434 | 0 | 3 | 0 | 0 | 0 |
| Capture-261 | auto / 1,048,576 B / 2.000 | 2,321 | 61 | 0 | 0 | 61 | 62 | 2,321 | 0 | 59 |
| Capture-261 | dag / 1,048,576 B / 2.000 | 1,007,136,168 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Capture-261 | Full / 4,710,796,288 B | 265 | 265 | 265 | 456 | 0 | 3 | 0 | 0 | 0 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 29 | 13 | 5 | 7 | 8 | 12 | 13 | 8 | 0 |
| Coprime rotation | dag / 1,048,576 B / 2.000 | 4,456,447 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Coprime rotation | Full / 16,777,212 B | 3 | 3 | 3 | 5 | 0 | 3 | 0 | 0 | 0 |
| Coprime rotation | rotate / 1,048,576 B / 2.000 | 4,196,352 | 2 | 0 | 0 | 2 | 3 | 0 | 0 | 0 |
| Coprime rotation | snapshot / 1,048,576 B / 2.000 | 29 | 13 | 5 | 7 | 8 | 12 | 13 | 8 | 0 |
| Coprime rotation | reuse / 1,048,576 B / 2.000 | 39 | 20 | 6 | 9 | 14 | 21 | 20 | 12 | 0 |
| Disjoint copy | auto / 1,048,576 B / 2.000 | 1 | 1 | 1 | 1 | 0 | 2 | 1 | 0 | 1 |
| Disjoint copy | dag / 1,048,576 B / 2.000 | 4,194,304 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Disjoint copy | Full / 33,554,432 B | 3 | 3 | 3 | 3 | 0 | 3 | 0 | 0 | 0 |
| Disjoint copy | waves / 1,048,576 B / 2.000 | 1 | 1 | 1 | 1 | 0 | 2 | 1 | 0 | 1 |
| Equal swap | auto / 1,048,576 B / 2.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Equal swap | dag / 1,048,576 B / 2.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Equal swap | Full / 134,217,728 B | 3 | 3 | 3 | 3 | 0 | 3 | 0 | 0 | 0 |
| Equal swap | rotate / 1,048,576 B / 2.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 0 | 0 | 0 |
| Equal swap | snapshot / 1,048,576 B / 2.000 | 192 | 64 | 0 | 0 | 64 | 65 | 64 | 64 | 0 |
| Equal swap | reuse / 1,048,576 B / 2.000 | 201 | 67 | 0 | 0 | 67 | 68 | 67 | 67 | 0 |
| Fibonacci swap | auto / 1,048,576 B / 2.000 | 174 | 37 | 2 | 4 | 35 | 37 | 37 | 35 | 0 |
| Fibonacci swap | dag / 1,048,576 B / 2.000 | 24,417,579 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Fibonacci swap | Full / 96,631,268 B | 3 | 3 | 3 | 6 | 0 | 3 | 0 | 0 | 0 |
| Fibonacci swap | rotate / 1,048,576 B / 2.000 | 24,169,619 | 2 | 0 | 0 | 2 | 3 | 0 | 0 | 0 |
| Fibonacci swap | snapshot / 1,048,576 B / 2.000 | 235 | 20 | 2 | 4 | 18 | 20 | 20 | 18 | 0 |
| Fibonacci swap | reuse / 1,048,576 B / 2.000 | 174 | 37 | 2 | 4 | 35 | 37 | 37 | 35 | 0 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 9,033 | 496 | 0 | 0 | 496 | 497 | 9,033 | 0 | 496 |
| Gaps 64 | dag / 1,048,576 B / 2.000 | 36,857,692 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Gaps 64 | Full / 148,443,804 B | 65 | 65 | 65 | 130 | 0 | 3 | 0 | 0 | 0 |
| Gaps 64 | waves / 1,048,576 B / 2.000 | 9,033 | 9,033 | 9,033 | 9,092 | 0 | 505 | 9,033 | 0 | 496 |
| Left shift 1048576 B | auto / 1,048,576 B / 2.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Left shift 1048576 B | dag / 1,048,576 B / 2.000 | 17,039,360 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Left shift 1048576 B | Full / 68,157,440 B | 2 | 2 | 2 | 2 | 0 | 3 | 0 | 0 | 0 |
| Left shift 256 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Left shift 256 B | dag / 1,048,576 B / 2.000 | 17,039,296 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Left shift 256 B | Full / 67,109,120 B | 2 | 2 | 2 | 3 | 0 | 3 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Left shift 4096 B | dag / 1,048,576 B / 2.000 | 17,038,336 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Left shift 4096 B | Full / 67,112,960 B | 2 | 2 | 2 | 3 | 0 | 3 | 0 | 0 | 0 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | 197 | 69 | 5 | 7 | 64 | 68 | 69 | 64 | 0 |
| Near-equal swap | dag / 1,048,576 B / 2.000 | 33,814,545 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Near-equal swap | Full / 134,217,732 B | 3 | 3 | 3 | 5 | 0 | 3 | 0 | 0 | 0 |
| Near-equal swap | rotate / 1,048,576 B / 2.000 | 33,570,826 | 2 | 0 | 0 | 2 | 3 | 0 | 0 | 0 |
| Random 1024 | auto / 1,048,576 B / 2.000 | 47,122 | 7 | 0 | 0 | 7 | 8 | 7,581 | 0 | 0 |
| Random 1024 | dag / 1,048,576 B / 2.000 | 555,488,641 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 1024 | Full / 2,220,906,456 B | 1,025 | 1,025 | 1,025 | 2,052 | 0 | 3 | 0 | 0 | 0 |
| Random 16 | auto / 1,048,576 B / 2.000 | 278 | 59 | 20 | 26 | 39 | 44 | 59 | 39 | 0 |
| Random 16 | dag / 1,048,576 B / 2.000 | 9,464,275 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 16 | Full / 36,833,928 B | 16 | 16 | 16 | 32 | 0 | 3 | 0 | 0 | 0 |
| Random 16 | snapshot / 1,048,576 B / 2.000 | 856 | 82 | 15 | 20 | 67 | 69 | 82 | 67 | 0 |
| Random 16 | reuse / 1,048,576 B / 2.000 | 278 | 59 | 20 | 26 | 39 | 44 | 59 | 39 | 0 |
| Random 256 | auto / 1,048,576 B / 2.000 | 10,713 | 35 | 0 | 0 | 35 | 36 | 1,704 | 0 | 0 |
| Random 256 | dag / 1,048,576 B / 2.000 | 136,627,399 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 256 | Full / 545,462,628 B | 255 | 255 | 255 | 510 | 0 | 3 | 0 | 0 | 0 |
| Random 64 | auto / 1,048,576 B / 2.000 | 1,538 | 9 | 0 | 0 | 9 | 10 | 306 | 0 | 0 |
| Random 64 | dag / 1,048,576 B / 2.000 | 32,002,184 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 64 | Full / 126,967,976 B | 63 | 63 | 63 | 126 | 0 | 3 | 0 | 0 | 0 |
| Random 64 seed 20261226 | auto / 1,048,576 B / 2.000 | 583 | 3 | 0 | 0 | 3 | 4 | 185 | 0 | 0 |
| Random 64 seed 20261226 | dag / 1,048,576 B / 2.000 | 1,695,872 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 64 seed 20261226 | Full / 5,814,388 B | 65 | 65 | 65 | 103 | 0 | 3 | 0 | 0 | 0 |
| Random 64 seed 20261227 | auto / 1,048,576 B / 2.000 | 479 | 127 | 65 | 67 | 62 | 66 | 127 | 62 | 0 |
| Random 64 seed 20261227 | dag / 1,048,576 B / 2.000 | 1,648,088 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 64 seed 20261227 | Full / 5,650,576 B | 64 | 64 | 64 | 106 | 0 | 3 | 0 | 0 | 0 |
| Random 64 seed 512 | auto / 1,048,576 B / 2.000 | 615 | 3 | 0 | 0 | 3 | 4 | 194 | 0 | 0 |
| Random 64 seed 512 | dag / 1,048,576 B / 2.000 | 1,638,383 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 64 seed 512 | Full / 5,617,308 B | 65 | 65 | 65 | 102 | 0 | 3 | 0 | 0 | 0 |
| Right shift 1048576 B | auto / 1,048,576 B / 2.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Right shift 1048576 B | dag / 1,048,576 B / 2.000 | 17,039,360 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Right shift 1048576 B | Full / 68,157,440 B | 2 | 2 | 2 | 2 | 0 | 3 | 0 | 0 | 0 |
| Right shift 256 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Right shift 256 B | dag / 1,048,576 B / 2.000 | 17,039,296 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Right shift 256 B | Full / 67,109,120 B | 2 | 2 | 2 | 3 | 0 | 3 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Right shift 4096 B | dag / 1,048,576 B / 2.000 | 17,038,336 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Right shift 4096 B | Full / 67,112,960 B | 2 | 2 | 2 | 3 | 0 | 3 | 0 | 0 | 0 |
| Right shift 4096 B | waves / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Single cycle | auto / 1,048,576 B / 2.000 | 6 | 7 | 5 | 7 | 2 | 7 | 7 | 0 | 0 |
| Single cycle | dag / 1,048,576 B / 2.000 | 4,456,448 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Single cycle | Full / 16,777,216 B | 3 | 3 | 3 | 4 | 0 | 3 | 0 | 0 | 0 |
| Single cycle | rotate / 1,048,576 B / 2.000 | 4,196,354 | 2 | 0 | 0 | 2 | 3 | 0 | 0 | 0 |
| Skew swap | auto / 1,048,576 B / 2.000 | 6 | 7 | 5 | 7 | 2 | 7 | 7 | 0 | 0 |
| Skew swap | dag / 1,048,576 B / 2.000 | 17,035,329 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Skew swap | Full / 67,108,868 B | 3 | 3 | 3 | 4 | 0 | 3 | 0 | 0 | 0 |
| Skew swap | rotate / 1,048,576 B / 2.000 | 16,785,414 | 2 | 0 | 0 | 2 | 3 | 0 | 0 | 0 |
| Three blocks | auto / 1,048,576 B / 2.000 | 149 | 17 | 4 | 7 | 13 | 17 | 17 | 13 | 0 |
| Three blocks | dag / 1,048,576 B / 2.000 | 31,018,918 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Three blocks | Full / 123,033,016 B | 3 | 3 | 3 | 6 | 0 | 3 | 0 | 0 | 0 |
| Three blocks | snapshot / 1,048,576 B / 2.000 | 149 | 17 | 4 | 7 | 13 | 17 | 17 | 13 | 0 |
| Three blocks | reuse / 1,048,576 B / 2.000 | 190 | 49 | 11 | 15 | 38 | 50 | 49 | 34 | 0 |

</details>

<details>
<summary>Arc A770 schedule counters</summary>

| Layout | Profile / grant / WA limit | Program calls | Blocked repeats | DAG workers | Metadata B |
| --- | --- | --- | --- | --- | --- |
| Aligned 1024 | auto / 1,048,576 B / 2.000 | 12,362 | 0 | 0 | 172,120 |
| Aligned 1024 | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 998,344 |
| Aligned 1024 | Full / 96,165,888 B | 0 | 0 | 0 | 0 |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | 2,917 | 0 | 0 | 45,816 |
| Aligned 256 seed 20261226 | dag / 1,048,576 B / 2.000 | 0 | 0 | 261,120 | 245,176 |
| Aligned 256 seed 20261226 | Full / 22,925,312 B | 0 | 0 | 0 | 0 |
| Aligned 256 seed 20261227 | auto / 1,048,576 B / 2.000 | 2,691 | 0 | 0 | 45,144 |
| Aligned 256 seed 20261227 | dag / 1,048,576 B / 2.000 | 0 | 0 | 254,976 | 233,080 |
| Aligned 256 seed 20261227 | Full / 22,282,240 B | 0 | 0 | 0 | 0 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | 3,043 | 1 | 0 | 45,592 |
| Aligned 256 seed 512 | dag / 1,048,576 B / 2.000 | 0 | 0 | 264,192 | 256,016 |
| Aligned 256 seed 512 | Full / 22,892,544 B | 0 | 0 | 0 | 0 |
| Capture-109 | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 86,448 |
| Capture-109 | dag / 1,048,576 B / 2.000 | 0 | 0 | 84,828,064 | 941,792 |
| Capture-109 | Full / 4,684,786,160 B | 0 | 0 | 0 | 0 |
| Capture-254 | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 150,336 |
| Capture-254 | dag / 1,048,576 B / 2.000 | 0 | 0 | 110,049,922 | 1,551,728 |
| Capture-254 | Full / 4,700,110,720 B | 0 | 0 | 0 | 0 |
| Capture-261 | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 111,360 |
| Capture-261 | dag / 1,048,576 B / 2.000 | 0 | 0 | 106,694,312 | 1,625,472 |
| Capture-261 | Full / 4,710,796,288 B | 0 | 0 | 0 | 0 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 29 | 8 | 0 | 0 |
| Coprime rotation | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 664 |
| Coprime rotation | Full / 16,777,212 B | 0 | 0 | 0 | 0 |
| Coprime rotation | rotate / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Coprime rotation | snapshot / 1,048,576 B / 2.000 | 29 | 8 | 0 | 0 |
| Coprime rotation | reuse / 1,048,576 B / 2.000 | 39 | 7 | 0 | 0 |
| Disjoint copy | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Disjoint copy | dag / 1,048,576 B / 2.000 | 0 | 0 | 4,194,304 | 312 |
| Disjoint copy | Full / 33,554,432 B | 0 | 0 | 0 | 0 |
| Disjoint copy | waves / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Equal swap | auto / 1,048,576 B / 2.000 | 0 | 0 | 16,777,216 | 328 |
| Equal swap | dag / 1,048,576 B / 2.000 | 0 | 0 | 16,777,216 | 328 |
| Equal swap | Full / 134,217,728 B | 0 | 0 | 0 | 0 |
| Equal swap | rotate / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Equal swap | snapshot / 1,048,576 B / 2.000 | 192 | 0 | 0 | 0 |
| Equal swap | reuse / 1,048,576 B / 2.000 | 201 | 0 | 0 | 0 |
| Fibonacci swap | auto / 1,048,576 B / 2.000 | 174 | 0 | 0 | 0 |
| Fibonacci swap | dag / 1,048,576 B / 2.000 | 0 | 0 | 259,762 | 6,296 |
| Fibonacci swap | Full / 96,631,268 B | 0 | 0 | 0 | 0 |
| Fibonacci swap | rotate / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Fibonacci swap | snapshot / 1,048,576 B / 2.000 | 235 | 0 | 0 | 0 |
| Fibonacci swap | reuse / 1,048,576 B / 2.000 | 174 | 0 | 0 | 0 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 433,584 |
| Gaps 64 | dag / 1,048,576 B / 2.000 | 0 | 0 | 755,722 | 740,232 |
| Gaps 64 | Full / 148,443,804 B | 0 | 0 | 0 | 0 |
| Gaps 64 | waves / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 1048576 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 1048576 B | dag / 1,048,576 B / 2.000 | 0 | 0 | 524,288 | 488 |
| Left shift 1048576 B | Full / 68,157,440 B | 0 | 0 | 0 | 0 |
| Left shift 256 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 256 B | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 488 |
| Left shift 256 B | Full / 67,109,120 B | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 488 |
| Left shift 4096 B | Full / 67,112,960 B | 0 | 0 | 0 | 0 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | 197 | 64 | 0 | 0 |
| Near-equal swap | dag / 1,048,576 B / 2.000 | 0 | 0 | 260,112 | 664 |
| Near-equal swap | Full / 134,217,732 B | 0 | 0 | 0 | 0 |
| Near-equal swap | rotate / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Random 1024 | auto / 1,048,576 B / 2.000 | 47,122 | 0 | 0 | 614,128 |
| Random 1024 | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,027 | 4,575,720 |
| Random 1024 | Full / 2,220,906,456 B | 0 | 0 | 0 | 0 |
| Random 16 | auto / 1,048,576 B / 2.000 | 278 | 0 | 0 | 0 |
| Random 16 | dag / 1,048,576 B / 2.000 | 0 | 0 | 255,793 | 59,016 |
| Random 16 | Full / 36,833,928 B | 0 | 0 | 0 | 0 |
| Random 16 | snapshot / 1,048,576 B / 2.000 | 856 | 0 | 0 | 0 |
| Random 16 | reuse / 1,048,576 B / 2.000 | 278 | 0 | 0 | 0 |
| Random 256 | auto / 1,048,576 B / 2.000 | 10,713 | 0 | 0 | 138,536 |
| Random 256 | dag / 1,048,576 B / 2.000 | 0 | 0 | 261,742 | 1,142,408 |
| Random 256 | Full / 545,462,628 B | 0 | 0 | 0 | 0 |
| Random 64 | auto / 1,048,576 B / 2.000 | 1,538 | 2 | 0 | 22,976 |
| Random 64 | dag / 1,048,576 B / 2.000 | 0 | 0 | 260,190 | 267,888 |
| Random 64 | Full / 126,967,976 B | 0 | 0 | 0 | 0 |
| Random 64 seed 20261226 | auto / 1,048,576 B / 2.000 | 583 | 0 | 0 | 11,608 |
| Random 64 seed 20261226 | dag / 1,048,576 B / 2.000 | 0 | 0 | 242,275 | 196,136 |
| Random 64 seed 20261226 | Full / 5,814,388 B | 0 | 0 | 0 | 0 |
| Random 64 seed 20261227 | auto / 1,048,576 B / 2.000 | 479 | 0 | 0 | 0 |
| Random 64 seed 20261227 | dag / 1,048,576 B / 2.000 | 0 | 0 | 235,444 | 203,352 |
| Random 64 seed 20261227 | Full / 5,650,576 B | 0 | 0 | 0 | 0 |
| Random 64 seed 512 | auto / 1,048,576 B / 2.000 | 615 | 0 | 0 | 11,928 |
| Random 64 seed 512 | dag / 1,048,576 B / 2.000 | 0 | 0 | 234,056 | 201,928 |
| Random 64 seed 512 | Full / 5,617,308 B | 0 | 0 | 0 | 0 |
| Right shift 1048576 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Right shift 1048576 B | dag / 1,048,576 B / 2.000 | 0 | 0 | 524,288 | 488 |
| Right shift 1048576 B | Full / 68,157,440 B | 0 | 0 | 0 | 0 |
| Right shift 256 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Right shift 256 B | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 488 |
| Right shift 256 B | Full / 67,109,120 B | 0 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Right shift 4096 B | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 488 |
| Right shift 4096 B | Full / 67,112,960 B | 0 | 0 | 0 | 0 |
| Right shift 4096 B | waves / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Single cycle | auto / 1,048,576 B / 2.000 | 6 | 0 | 0 | 0 |
| Single cycle | dag / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 488 |
| Single cycle | Full / 16,777,216 B | 0 | 0 | 0 | 0 |
| Single cycle | rotate / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Skew swap | auto / 1,048,576 B / 2.000 | 6 | 0 | 0 | 0 |
| Skew swap | dag / 1,048,576 B / 2.000 | 0 | 0 | 258,112 | 488 |
| Skew swap | Full / 67,108,868 B | 0 | 0 | 0 | 0 |
| Skew swap | rotate / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Three blocks | auto / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |
| Three blocks | dag / 1,048,576 B / 2.000 | 0 | 0 | 260,664 | 840 |
| Three blocks | Full / 123,033,016 B | 0 | 0 | 0 | 0 |
| Three blocks | snapshot / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |
| Three blocks | reuse / 1,048,576 B / 2.000 | 190 | 3 | 0 | 0 |

</details>

### Scratch and WA controls

| GPU | Layout | Requested profiles | Status | Detail |
| --- | --- | --- | --- | --- |
| RTX 5060 Ti | Near-equal swap | auto:4096:1000 | device lost | NVIDIA GeForce RTX 5060 Ti / NVIDIA 595.112.07 / Vulkan 1.4.329 / timestamp bits 64 vk::Device::waitForFences: ErrorDeviceLost |
| RTX 5060 Ti | Near-equal swap | auto:0:1000 | device lost | NVIDIA GeForce RTX 5060 Ti / NVIDIA 595.112.07 / Vulkan 1.4.329 / timestamp bits 64 vk::Device::waitForFences: ErrorDeviceLost |
| RTX 5060 Ti | Three blocks | auto:4096:1000 | device lost | NVIDIA GeForce RTX 5060 Ti / NVIDIA 595.112.07 / Vulkan 1.4.329 / timestamp bits 64 vk::Device::waitForFences: ErrorDeviceLost |
| RTX 5060 Ti | Three blocks | auto:0:1000 | device lost | NVIDIA GeForce RTX 5060 Ti / NVIDIA 595.112.07 / Vulkan 1.4.329 / timestamp bits 64 vk::Device::waitForFences: ErrorDeviceLost |
| Arc A770 | Near-equal swap | auto:4096:1000 | device lost | Intel(R) Arc(tm) A770 Graphics (DG2) / Intel open-source Mesa driver Mesa 26.2.4-1ubuntu1~26.04.1 / Vulkan 1.4.354 / timestamp bits 36 vk::Device::waitForFences: ErrorDeviceLost |
| Arc A770 | Near-equal swap | auto:0:1000 | device lost | Intel(R) Arc(tm) A770 Graphics (DG2) / Intel open-source Mesa driver Mesa 26.2.4-1ubuntu1~26.04.1 / Vulkan 1.4.354 / timestamp bits 36 vk::Device::waitForFences: ErrorDeviceLost |
| Arc A770 | Coprime rotation | auto:0:1000 | device lost | Intel(R) Arc(tm) A770 Graphics (DG2) / Intel open-source Mesa driver Mesa 26.2.4-1ubuntu1~26.04.1 / Vulkan 1.4.354 / timestamp bits 36 vk::Device::waitForFences: ErrorDeviceLost |
| Arc A770 | Coprime rotation | auto:4096:1000 | device lost | Intel(R) Arc(tm) A770 Graphics (DG2) / Intel open-source Mesa driver Mesa 26.2.4-1ubuntu1~26.04.1 / Vulkan 1.4.354 / timestamp bits 36 vk::Device::waitForFences: ErrorDeviceLost |
| Arc A770 | Three blocks | auto:4096:1000 | device lost | Intel(R) Arc(tm) A770 Graphics (DG2) / Intel open-source Mesa driver Mesa 26.2.4-1ubuntu1~26.04.1 / Vulkan 1.4.354 / timestamp bits 36 vk::Device::waitForFences: ErrorDeviceLost |
| Arc A770 | Three blocks | auto:0:1000 | device lost | Intel(R) Arc(tm) A770 Graphics (DG2) / Intel open-source Mesa driver Mesa 26.2.4-1ubuntu1~26.04.1 / Vulkan 1.4.354 / timestamp bits 36 vk::Device::waitForFences: ErrorDeviceLost |

<details>
<summary>RTX 5060 Ti timings (ms)</summary>

| Layout | Profile / grant / WA limit | Route | Trials | Plan med. | Schedule med. | Record med. | GPU first | GPU med. | GPU min–max | Total first | Total med. | Total min–max |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 512 | auto / 0 B / 1.000 | dag | 3 | 0.092 | 0.043 | 0.462 | 6.907 | 6.951 | 6.944–6.968 | 116.947 | 7.604 | 7.500–7.637 |
| Aligned 256 seed 512 | auto / 4,096 B / 1.000 | dag | 3 | 0.108 | 0.044 | 0.447 | 6.902 | 6.968 | 6.967–6.968 | 116.924 | 7.611 | 7.601–7.646 |
| Aligned 256 seed 512 | auto / 4,096 B / 2.000 | snapshot | 3 | 0.110 | 1.049 | 0.692 | 1.230 | 1.227 | 1.226–1.228 | 20.922 | 3.137 | 2.999–3.176 |
| Aligned 256 seed 512 | auto / 65,536 B / 1.250 | reuse | 3 | 0.109 | 0.730 | 0.723 | 1.010 | 1.010 | 1.009–1.012 | 20.405 | 2.630 | 2.536–2.659 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | reuse | 3 | 0.095 | 0.679 | 0.817 | 0.923 | 0.927 | 0.920–0.931 | 20.042 | 2.571 | 2.498–2.594 |
| Coprime rotation | auto / 0 B / 1.000 | dag | 3 | 0.008 | 0.002 | 0.366 | 2,536.847 | 2,540.722 | 2,536.808–2,546.318 | 2,646.513 | 2,541.501 | 2,537.311–2,546.844 |
| Coprime rotation | auto / 4,096 B / 1.000 | dag | 3 | 0.007 | 0.002 | 0.351 | 2,546.186 | 2,546.369 | 2,546.116–2,546.372 | 2,656.156 | 2,547.036 | 2,546.867–2,547.125 |
| Coprime rotation | auto / 4,096 B / 2.000 | snapshot | 3 | 0.005 | 0.142 | 2.632 | 2.808 | 2.795 | 2.794–2.799 | 24.911 | 5.654 | 5.629–5.868 |
| Coprime rotation | auto / 65,536 B / 1.250 | dag | 3 | 0.008 | 0.015 | 0.350 | 1.774 | 1.771 | 1.769–1.775 | 111.471 | 2.191 | 2.127–2.195 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.007 | 0.016 | 0.230 | 0.079 | 0.079 | 0.078–0.080 | 16.881 | 0.372 | 0.358–0.407 |
| Equal swap | auto / 0 B / 1.000 | dag | 3 | 0.007 | 0.001 | 0.387 | 0.896 | 0.893 | 0.886–0.913 | 25.834 | 1.326 | 1.321–1.333 |
| Equal swap | auto / 4,096 B / 1.000 | dag | 3 | 0.007 | 0.002 | 0.396 | 0.871 | 0.882 | 0.876–0.885 | 25.286 | 1.328 | 1.325–1.356 |
| Equal swap | auto / 4,096 B / 2.000 | dag | 3 | 0.007 | 0.002 | 0.386 | 0.874 | 0.886 | 0.885–0.942 | 25.445 | 1.326 | 1.320–1.381 |
| Equal swap | auto / 65,536 B / 1.250 | dag | 3 | 0.007 | 0.001 | 0.389 | 0.873 | 0.892 | 0.889–0.898 | 25.904 | 1.333 | 1.332–1.367 |
| Equal swap | auto / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.001 | 0.389 | 0.883 | 0.888 | 0.886–0.890 | 25.313 | 1.331 | 1.330–1.338 |
| Gaps 64 | auto / 0 B / 1.000 | waves | 3 | 0.142 | 6.377 | 1.777 | 6.423 | 6.402 | 6.391–6.426 | 16.983 | 14.789 | 14.745–14.816 |
| Gaps 64 | auto / 4,096 B / 1.000 | waves | 3 | 0.158 | 6.400 | 1.804 | 6.401 | 6.429 | 6.421–6.470 | 15.012 | 14.838 | 14.827–15.168 |
| Gaps 64 | auto / 4,096 B / 2.000 | waves | 3 | 0.146 | 6.378 | 1.819 | 6.398 | 6.433 | 6.423–6.447 | 14.840 | 14.836 | 14.801–15.147 |
| Gaps 64 | auto / 65,536 B / 1.250 | waves | 3 | 0.137 | 6.396 | 1.777 | 6.397 | 6.422 | 6.418–6.438 | 14.753 | 14.795 | 14.788–15.847 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | waves | 3 | 0.142 | 6.390 | 1.789 | 6.423 | 6.393 | 6.380–6.428 | 14.809 | 14.772 | 14.755–14.860 |
| Left shift 4096 B | auto / 0 B / 1.000 | waves | 3 | 0.007 | 0.004 | 0.228 | 5.246 | 5.256 | 5.242–5.259 | 43.389 | 5.539 | 5.523–5.541 |
| Left shift 4096 B | auto / 4,096 B / 1.000 | waves | 3 | 0.008 | 0.004 | 0.234 | 5.256 | 5.263 | 5.245–5.268 | 43.863 | 5.554 | 5.532–5.568 |
| Left shift 4096 B | auto / 4,096 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.232 | 10.346 | 10.375 | 10.345–10.384 | 48.341 | 10.654 | 10.627–10.709 |
| Left shift 4096 B | auto / 65,536 B / 1.250 | waves | 3 | 0.007 | 0.004 | 0.225 | 1.258 | 1.256 | 1.256–1.260 | 39.269 | 1.533 | 1.531–1.537 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.225 | 0.321 | 0.325 | 0.324–0.327 | 38.406 | 0.598 | 0.598–0.601 |
| Near-equal swap | auto / 4,096 B / 2.000 | dag | 3 | 0.007 | 1.083 | 0.405 | 54.123 | 54.102 | 54.012–54.311 | 166.387 | 55.732 | 55.629–56.088 |
| Near-equal swap | auto / 65,536 B / 1.250 | dag | 3 | 0.008 | 0.019 | 0.406 | 28.015 | 28.069 | 28.056–28.113 | 138.460 | 28.566 | 28.542–28.673 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.008 | 0.024 | 0.309 | 0.722 | 0.719 | 0.719–0.720 | 18.531 | 1.102 | 1.101–1.117 |
| Near-equal swap, small | auto / 0 B / 1.000 | dag | 3 | 0.007 | 0.002 | 0.335 | 40.059 | 40.059 | 40.058–40.062 | 149.807 | 40.531 | 40.523–40.789 |
| Near-equal swap, small | auto / 4,096 B / 1.000 | dag | 3 | 0.006 | 0.002 | 0.311 | 40.060 | 40.057 | 40.057–40.061 | 149.375 | 40.493 | 40.478–40.574 |
| Near-equal swap, small | auto / 4,096 B / 2.000 | snapshot | 3 | 0.002 | 0.010 | 0.250 | 0.058 | 0.059 | 0.058–0.059 | 16.895 | 0.366 | 0.359–0.370 |
| Near-equal swap, small | auto / 65,536 B / 1.250 | dag | 3 | 0.002 | 0.005 | 0.299 | 0.048 | 0.049 | 0.048–0.049 | 110.264 | 0.403 | 0.398–0.403 |
| Near-equal swap, small | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.002 | 0.002 | 0.218 | 0.013 | 0.013 | 0.013–0.014 | 0.298 | 0.278 | 0.276–0.278 |
| Right shift 4096 B | auto / 0 B / 1.000 | waves | 3 | 0.007 | 0.004 | 0.239 | 3.851 | 3.802 | 3.800–3.812 | 42.277 | 4.104 | 4.090–4.108 |
| Right shift 4096 B | auto / 4,096 B / 1.000 | waves | 3 | 0.007 | 0.004 | 0.234 | 3.814 | 3.802 | 3.796–3.804 | 41.821 | 4.087 | 4.079–4.090 |
| Right shift 4096 B | auto / 4,096 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.231 | 10.265 | 10.257 | 10.218–10.275 | 48.571 | 10.533 | 10.500–10.560 |
| Right shift 4096 B | auto / 65,536 B / 1.250 | waves | 3 | 0.008 | 0.004 | 0.226 | 1.244 | 1.237 | 1.237–1.238 | 39.302 | 1.515 | 1.511–1.519 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.226 | 0.322 | 0.325 | 0.322–0.326 | 38.500 | 0.598 | 0.597–0.599 |
| Three blocks | auto / 4,096 B / 1.000 | dag | 2 | 0.009 | 0.002 | 0.445 | 6,188.002 | 6,187.631 | 6,187.460–6,187.801 | 6,298.118 | 6,188.620 | 6,188.384–6,188.855 |
| Three blocks | auto / 4,096 B / 2.000 | snapshot | 3 | 0.009 | 0.934 | 3.632 | 13.677 | 13.651 | 13.642–13.652 | 40.038 | 18.316 | 18.241–18.332 |
| Three blocks | auto / 65,536 B / 1.250 | snapshot | 3 | 0.009 | 0.078 | 0.477 | 1.146 | 1.143 | 1.141–1.144 | 19.239 | 1.760 | 1.756–1.763 |
| Three blocks | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.027 | 0.291 | 0.728 | 0.736 | 0.734–0.736 | 18.432 | 1.111 | 1.109–1.135 |

</details>

<details>
<summary>RTX 5060 Ti host timing ranges (ms)</summary>

| Layout | Profile / grant / WA limit | Plan first | Plan min–max | Schedule first | Schedule min–max | Record first | Record min–max |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 512 | auto / 0 B / 1.000 | 0.240 | 0.081–0.105 | 0.037 | 0.042–0.044 | 109.674 | 0.384–0.465 |
| Aligned 256 seed 512 | auto / 4,096 B / 1.000 | 0.238 | 0.090–0.125 | 0.037 | 0.044–0.045 | 109.651 | 0.446–0.455 |
| Aligned 256 seed 512 | auto / 4,096 B / 2.000 | 0.227 | 0.078–0.143 | 1.825 | 1.005–1.054 | 17.567 | 0.635–0.697 |
| Aligned 256 seed 512 | auto / 65,536 B / 1.250 | 0.220 | 0.081–0.112 | 1.156 | 0.718–0.754 | 17.952 | 0.669–0.723 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | 0.242 | 0.086–0.108 | 1.086 | 0.659–0.682 | 17.708 | 0.764–0.819 |
| Coprime rotation | auto / 0 B / 1.000 | 0.014 | 0.007–0.008 | 0.002 | 0.002–0.002 | 109.416 | 0.361–0.382 |
| Coprime rotation | auto / 4,096 B / 1.000 | 0.017 | 0.007–0.007 | 0.002 | 0.002–0.002 | 109.782 | 0.347–0.352 |
| Coprime rotation | auto / 4,096 B / 2.000 | 0.014 | 0.003–0.008 | 0.275 | 0.140–0.148 | 21.703 | 2.604–2.832 |
| Coprime rotation | auto / 65,536 B / 1.250 | 0.006 | 0.003–0.016 | 0.014 | 0.010–0.016 | 109.597 | 0.305–0.351 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 0.008 | 0.003–0.008 | 0.014 | 0.012–0.018 | 16.706 | 0.225–0.264 |
| Equal swap | auto / 0 B / 1.000 | 0.018 | 0.007–0.007 | 0.001 | 0.001–0.002 | 24.835 | 0.354–0.388 |
| Equal swap | auto / 4,096 B / 1.000 | 0.023 | 0.007–0.008 | 0.001 | 0.001–0.002 | 24.306 | 0.389–0.419 |
| Equal swap | auto / 4,096 B / 2.000 | 0.007 | 0.007–0.008 | 0.001 | 0.001–0.002 | 24.488 | 0.383–0.387 |
| Equal swap | auto / 65,536 B / 1.250 | 0.006 | 0.007–0.008 | 0.001 | 0.001–0.001 | 24.935 | 0.388–0.415 |
| Equal swap | auto / 1,048,576 B / 2.000 | 0.007 | 0.007–0.008 | 0.002 | 0.001–0.002 | 24.337 | 0.388–0.399 |
| Gaps 64 | auto / 0 B / 1.000 | 0.706 | 0.137–0.148 | 6.371 | 6.370–6.396 | 3.406 | 1.769–1.819 |
| Gaps 64 | auto / 4,096 B / 1.000 | 0.133 | 0.146–0.169 | 6.398 | 6.397–6.428 | 2.014 | 1.779–2.027 |
| Gaps 64 | auto / 4,096 B / 2.000 | 0.145 | 0.144–0.261 | 6.446 | 6.375–6.468 | 1.778 | 1.794–1.881 |
| Gaps 64 | auto / 65,536 B / 1.250 | 0.142 | 0.137–0.142 | 6.368 | 6.384–6.418 | 1.783 | 1.755–1.787 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 0.154 | 0.141–0.154 | 6.402 | 6.374–6.397 | 1.765 | 1.785–1.820 |
| Left shift 4096 B | auto / 0 B / 1.000 | 0.014 | 0.007–0.008 | 0.004 | 0.004–0.004 | 38.050 | 0.224–0.229 |
| Left shift 4096 B | auto / 4,096 B / 1.000 | 0.019 | 0.007–0.009 | 0.004 | 0.004–0.004 | 38.506 | 0.232–0.249 |
| Left shift 4096 B | auto / 4,096 B / 2.000 | 0.008 | 0.007–0.007 | 0.004 | 0.004–0.004 | 37.896 | 0.230–0.276 |
| Left shift 4096 B | auto / 65,536 B / 1.250 | 0.008 | 0.007–0.008 | 0.005 | 0.004–0.005 | 37.919 | 0.225–0.227 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 0.015 | 0.007–0.008 | 0.004 | 0.004–0.004 | 37.990 | 0.222–0.228 |
| Near-equal swap | auto / 4,096 B / 2.000 | 0.020 | 0.007–0.008 | 2.429 | 1.078–1.257 | 109.656 | 0.387–0.409 |
| Near-equal swap | auto / 65,536 B / 1.250 | 0.008 | 0.007–0.008 | 0.027 | 0.019–0.019 | 110.249 | 0.395–0.406 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | 0.007 | 0.007–0.008 | 0.020 | 0.023–0.025 | 17.703 | 0.309–0.324 |
| Near-equal swap, small | auto / 0 B / 1.000 | 0.007 | 0.007–0.007 | 0.002 | 0.001–0.002 | 109.584 | 0.335–0.336 |
| Near-equal swap, small | auto / 4,096 B / 1.000 | 0.006 | 0.006–0.007 | 0.002 | 0.002–0.002 | 109.112 | 0.311–0.312 |
| Near-equal swap, small | auto / 4,096 B / 2.000 | 0.014 | 0.002–0.006 | 0.016 | 0.010–0.014 | 16.732 | 0.248–0.252 |
| Near-equal swap, small | auto / 65,536 B / 1.250 | 0.006 | 0.002–0.006 | 0.008 | 0.004–0.008 | 110.128 | 0.297–0.301 |
| Near-equal swap, small | auto / 1,048,576 B / 2.000 | 0.011 | 0.002–0.002 | 0.005 | 0.002–0.002 | 0.231 | 0.216–0.219 |
| Right shift 4096 B | auto / 0 B / 1.000 | 0.013 | 0.007–0.019 | 0.004 | 0.003–0.004 | 38.336 | 0.225–0.250 |
| Right shift 4096 B | auto / 4,096 B / 1.000 | 0.021 | 0.007–0.007 | 0.004 | 0.003–0.004 | 37.904 | 0.233–0.234 |
| Right shift 4096 B | auto / 4,096 B / 2.000 | 0.016 | 0.007–0.007 | 0.004 | 0.004–0.004 | 38.218 | 0.228–0.233 |
| Right shift 4096 B | auto / 65,536 B / 1.250 | 0.007 | 0.007–0.008 | 0.004 | 0.004–0.004 | 37.973 | 0.224–0.233 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 0.006 | 0.007–0.007 | 0.004 | 0.003–0.004 | 38.092 | 0.225–0.227 |
| Three blocks | auto / 4,096 B / 1.000 | 0.024 | 0.009–0.009 | 0.003 | 0.002–0.002 | 109.939 | 0.444–0.446 |
| Three blocks | auto / 4,096 B / 2.000 | 0.008 | 0.009–0.009 | 1.610 | 0.922–0.937 | 24.628 | 3.550–3.643 |
| Three blocks | auto / 65,536 B / 1.250 | 0.009 | 0.009–0.009 | 0.085 | 0.078–0.079 | 17.918 | 0.473–0.481 |
| Three blocks | auto / 1,048,576 B / 2.000 | 0.008 | 0.008–0.009 | 0.034 | 0.026–0.034 | 17.592 | 0.289–0.319 |

</details>

<details>
<summary>RTX 5060 Ti traffic and scratch</summary>

| Layout | Profile / grant / WA limit | Route | Reason / fallback | Moved B | Managed B | Scratch writes B | Peak scratch B | Managed WA | Total WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 512 | auto / 0 B / 1.000 | dag | closed_only | 22,892,544 | 22,892,544 | 0 | 0 | 1.000000 | 1.000000 |
| Aligned 256 seed 512 | auto / 4,096 B / 1.000 | dag | closed_only | 22,892,544 | 22,892,544 | 0 | 0 | 1.000000 | 1.000000 |
| Aligned 256 seed 512 | auto / 4,096 B / 2.000 | snapshot | snapshot | 22,892,544 | 22,892,544 | 36,864 | 4,096 | 1.000000 | 1.001610 |
| Aligned 256 seed 512 | auto / 65,536 B / 1.250 | reuse | reuse | 22,892,544 | 25,120,768 | 2,322,432 | 59,948 | 1.097334 | 1.198783 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | reuse | reuse | 22,892,544 | 28,733,440 | 6,909,952 | 1,040,384 | 1.255144 | 1.556987 |
| Coprime rotation | auto / 0 B / 1.000 | dag | closed_only | 16,777,212 | 16,777,212 | 0 | 0 | 1.000000 | 1.000000 |
| Coprime rotation | auto / 4,096 B / 1.000 | dag | closed_only | 16,777,212 | 16,777,212 | 0 | 0 | 1.000000 | 1.000000 |
| Coprime rotation | auto / 4,096 B / 2.000 | snapshot | snapshot | 16,777,212 | 16,777,212 | 8,388,604 | 4,096 | 1.000000 | 1.500000 |
| Coprime rotation | auto / 65,536 B / 1.250 | dag | program_write_limit | 16,777,212 | 16,777,212 | 65,536 | 65,536 | 1.000000 | 1.003906 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 16,777,212 | 16,777,212 | 8,388,608 | 1,048,576 | 1.000000 | 1.500000 |
| Equal swap | auto / 0 B / 1.000 | dag | closed_only | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | auto / 4,096 B / 1.000 | dag | closed_only | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | auto / 4,096 B / 2.000 | dag | closed_only | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | auto / 65,536 B / 1.250 | dag | closed_only | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | auto / 1,048,576 B / 2.000 | dag | closed_only | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | auto / 0 B / 1.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | auto / 4,096 B / 1.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | auto / 4,096 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | auto / 65,536 B / 1.250 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Left shift 4096 B | auto / 0 B / 1.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Left shift 4096 B | auto / 4,096 B / 1.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Left shift 4096 B | auto / 4,096 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 4,096 | 4,096 | 1.000000 | 1.000061 |
| Left shift 4096 B | auto / 65,536 B / 1.250 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 65,536 | 65,536 | 1.000000 | 1.000977 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Near-equal swap | auto / 4,096 B / 2.000 | dag | program_command_limit | 134,217,732 | 134,217,732 | 4,096 | 4,096 | 1.000000 | 1.000031 |
| Near-equal swap | auto / 65,536 B / 1.250 | dag | program_write_limit | 134,217,732 | 134,217,732 | 65,508 | 65,508 | 1.000000 | 1.000488 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 134,217,732 | 134,217,732 | 67,108,868 | 1,048,576 | 1.000000 | 1.500000 |
| Near-equal swap, small | auto / 0 B / 1.000 | dag | closed_only | 262,148 | 262,148 | 0 | 0 | 1.000000 | 1.000000 |
| Near-equal swap, small | auto / 4,096 B / 1.000 | dag | closed_only | 262,148 | 262,148 | 0 | 0 | 1.000000 | 1.000000 |
| Near-equal swap, small | auto / 4,096 B / 2.000 | snapshot | snapshot | 262,148 | 262,148 | 131,072 | 4,096 | 1.000000 | 1.499992 |
| Near-equal swap, small | auto / 65,536 B / 1.250 | dag | program_write_limit | 262,148 | 262,148 | 52,432 | 52,432 | 1.000000 | 1.200009 |
| Near-equal swap, small | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 262,148 | 262,148 | 262,148 | 262,148 | 1.000000 | 2.000000 |
| Right shift 4096 B | auto / 0 B / 1.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Right shift 4096 B | auto / 4,096 B / 1.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Right shift 4096 B | auto / 4,096 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 4,096 | 4,096 | 1.000000 | 1.000061 |
| Right shift 4096 B | auto / 65,536 B / 1.250 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 65,536 | 65,536 | 1.000000 | 1.000977 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Three blocks | auto / 4,096 B / 1.000 | dag | closed_only | 123,033,016 | 123,033,016 | 0 | 0 | 1.000000 | 1.000000 |
| Three blocks | auto / 4,096 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 4,096 | 1.000000 | 1.090909 |
| Three blocks | auto / 65,536 B / 1.250 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 65,536 | 1.000000 | 1.090909 |
| Three blocks | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |

</details>

<details>
<summary>RTX 5060 Ti movement commands</summary>

| Layout | Profile / grant / WA limit | Logical transfers | Move cmds | Copy cmds | Copy regions | Dispatches | Barriers | Command bound | Chains | Waves |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 512 | auto / 0 B / 1.000 | 5,723,136 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Aligned 256 seed 512 | auto / 4,096 B / 1.000 | 5,723,136 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Aligned 256 seed 512 | auto / 4,096 B / 2.000 | 5,598 | 401 | 0 | 0 | 401 | 402 | 401 | 401 | 0 |
| Aligned 256 seed 512 | auto / 65,536 B / 1.250 | 3,991 | 419 | 20 | 34 | 399 | 420 | 433 | 399 | 0 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | 3,043 | 484 | 24 | 165 | 460 | 485 | 625 | 460 | 0 |
| Coprime rotation | auto / 0 B / 1.000 | 4,194,303 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Coprime rotation | auto / 4,096 B / 1.000 | 4,194,303 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Coprime rotation | auto / 4,096 B / 2.000 | 6,154 | 2,052 | 2 | 3 | 2,050 | 2,053 | 2,053 | 2,050 | 0 |
| Coprime rotation | auto / 65,536 B / 1.250 | 4,210,687 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 29 | 11 | 3 | 5 | 8 | 12 | 13 | 8 | 0 |
| Equal swap | auto / 0 B / 1.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Equal swap | auto / 4,096 B / 1.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Equal swap | auto / 4,096 B / 2.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Equal swap | auto / 65,536 B / 1.250 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Equal swap | auto / 1,048,576 B / 2.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Gaps 64 | auto / 0 B / 1.000 | 9,033 | 496 | 496 | 9,033 | 0 | 497 | 9,033 | 0 | 496 |
| Gaps 64 | auto / 4,096 B / 1.000 | 9,033 | 496 | 496 | 9,033 | 0 | 497 | 9,033 | 0 | 496 |
| Gaps 64 | auto / 4,096 B / 2.000 | 9,033 | 496 | 496 | 9,033 | 0 | 497 | 9,033 | 0 | 496 |
| Gaps 64 | auto / 65,536 B / 1.250 | 9,033 | 496 | 496 | 9,033 | 0 | 497 | 9,033 | 0 | 496 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 9,033 | 496 | 496 | 9,033 | 0 | 497 | 9,033 | 0 | 496 |
| Left shift 4096 B | auto / 0 B / 1.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Left shift 4096 B | auto / 4,096 B / 1.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Left shift 4096 B | auto / 4,096 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Left shift 4096 B | auto / 65,536 B / 1.250 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Near-equal swap | auto / 4,096 B / 2.000 | 33,555,457 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Near-equal swap | auto / 65,536 B / 1.250 | 33,570,810 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | 197 | 67 | 3 | 5 | 64 | 68 | 69 | 64 | 0 |
| Near-equal swap, small | auto / 0 B / 1.000 | 65,537 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Near-equal swap, small | auto / 4,096 B / 1.000 | 65,537 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Near-equal swap, small | auto / 4,096 B / 2.000 | 103 | 38 | 4 | 5 | 34 | 39 | 39 | 34 | 0 |
| Near-equal swap, small | auto / 65,536 B / 1.250 | 78,645 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Near-equal swap, small | auto / 1,048,576 B / 2.000 | 4 | 2 | 2 | 4 | 0 | 3 | 4 | 0 | 0 |
| Right shift 4096 B | auto / 0 B / 1.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Right shift 4096 B | auto / 4,096 B / 1.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Right shift 4096 B | auto / 4,096 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Right shift 4096 B | auto / 65,536 B / 1.250 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Three blocks | auto / 4,096 B / 1.000 | 30,758,254 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Three blocks | auto / 4,096 B / 2.000 | 32,861 | 2,742 | 3 | 4 | 2,739 | 2,743 | 2,743 | 2,739 | 0 |
| Three blocks | auto / 65,536 B / 1.250 | 2,069 | 176 | 3 | 4 | 173 | 177 | 177 | 173 | 0 |
| Three blocks | auto / 1,048,576 B / 2.000 | 149 | 16 | 3 | 4 | 13 | 17 | 17 | 13 | 0 |

</details>

<details>
<summary>RTX 5060 Ti schedule counters</summary>

| Layout | Profile / grant / WA limit | Program calls | Blocked repeats | DAG workers | Metadata B |
| --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 512 | auto / 0 B / 1.000 | 0 | 0 | 9,216 | 256,016 |
| Aligned 256 seed 512 | auto / 4,096 B / 1.000 | 0 | 0 | 9,216 | 256,016 |
| Aligned 256 seed 512 | auto / 4,096 B / 2.000 | 5,598 | 0 | 0 | 0 |
| Aligned 256 seed 512 | auto / 65,536 B / 1.250 | 3,991 | 1 | 0 | 0 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | 3,043 | 1 | 0 | 0 |
| Coprime rotation | auto / 0 B / 1.000 | 0 | 0 | 1 | 664 |
| Coprime rotation | auto / 4,096 B / 1.000 | 0 | 0 | 1 | 664 |
| Coprime rotation | auto / 4,096 B / 2.000 | 6,154 | 2,049 | 0 | 0 |
| Coprime rotation | auto / 65,536 B / 1.250 | 0 | 0 | 16,384 | 664 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 29 | 8 | 0 | 0 |
| Equal swap | auto / 0 B / 1.000 | 0 | 0 | 16,777,216 | 328 |
| Equal swap | auto / 4,096 B / 1.000 | 0 | 0 | 16,777,216 | 328 |
| Equal swap | auto / 4,096 B / 2.000 | 0 | 0 | 16,777,216 | 328 |
| Equal swap | auto / 65,536 B / 1.250 | 0 | 0 | 16,777,216 | 328 |
| Equal swap | auto / 1,048,576 B / 2.000 | 0 | 0 | 16,777,216 | 328 |
| Gaps 64 | auto / 0 B / 1.000 | 0 | 0 | 0 | 0 |
| Gaps 64 | auto / 4,096 B / 1.000 | 0 | 0 | 0 | 0 |
| Gaps 64 | auto / 4,096 B / 2.000 | 0 | 0 | 0 | 0 |
| Gaps 64 | auto / 65,536 B / 1.250 | 0 | 0 | 0 | 0 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 0 B / 1.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 4,096 B / 1.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 4,096 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 65,536 B / 1.250 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Near-equal swap | auto / 4,096 B / 2.000 | 0 | 0 | 1,024 | 664 |
| Near-equal swap | auto / 65,536 B / 1.250 | 0 | 0 | 16,377 | 664 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | 197 | 64 | 0 | 0 |
| Near-equal swap, small | auto / 0 B / 1.000 | 0 | 0 | 1 | 664 |
| Near-equal swap, small | auto / 4,096 B / 1.000 | 0 | 0 | 1 | 664 |
| Near-equal swap, small | auto / 4,096 B / 2.000 | 103 | 32 | 0 | 0 |
| Near-equal swap, small | auto / 65,536 B / 1.250 | 0 | 0 | 13,108 | 664 |
| Near-equal swap, small | auto / 1,048,576 B / 2.000 | 4 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 0 B / 1.000 | 0 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 4,096 B / 1.000 | 0 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 4,096 B / 2.000 | 0 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 65,536 B / 1.250 | 0 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Three blocks | auto / 4,096 B / 1.000 | 0 | 0 | 2 | 840 |
| Three blocks | auto / 4,096 B / 2.000 | 32,861 | 2,736 | 0 | 0 |
| Three blocks | auto / 65,536 B / 1.250 | 2,069 | 170 | 0 | 0 |
| Three blocks | auto / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |

</details>

<details>
<summary>Arc A770 timings (ms)</summary>

| Layout | Profile / grant / WA limit | Route | Trials | Plan med. | Schedule med. | Record med. | GPU first | GPU med. | GPU min–max | Total first | Total med. | Total min–max |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 512 | auto / 0 B / 1.000 | dag | 3 | 0.093 | 0.038 | 0.226 | 37.171 | 30.840 | 28.765–33.426 | 39.641 | 31.649 | 29.560–34.517 |
| Aligned 256 seed 512 | auto / 4,096 B / 1.000 | dag | 3 | 0.095 | 0.038 | 0.205 | 49.280 | 22.994 | 22.986–23.011 | 51.866 | 23.835 | 23.785–24.829 |
| Aligned 256 seed 512 | auto / 4,096 B / 2.000 | snapshot | 3 | 0.090 | 1.074 | 0.217 | 4.510 | 4.551 | 4.529–4.565 | 7.963 | 6.213 | 6.121–6.282 |
| Aligned 256 seed 512 | auto / 65,536 B / 1.250 | reuse | 3 | 0.092 | 0.720 | 0.235 | 5.502 | 5.512 | 5.500–5.553 | 8.491 | 6.966 | 6.880–7.058 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | reuse | 3 | 0.089 | 0.660 | 0.384 | 2.823 | 2.825 | 2.822–2.828 | 5.771 | 4.268 | 4.194–4.330 |
| Coprime rotation | auto / 4,096 B / 2.000 | snapshot | 3 | 0.005 | 0.142 | 0.656 | 8.176 | 8.174 | 8.173–8.196 | 11.070 | 9.285 | 9.267–9.288 |
| Coprime rotation | auto / 65,536 B / 1.250 | dag | 3 | 0.006 | 0.014 | 0.052 | 6.041 | 6.040 | 6.027–6.042 | 7.840 | 6.464 | 6.446–6.500 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.006 | 0.012 | 0.037 | 0.396 | 0.392 | 0.389–0.392 | 0.974 | 0.762 | 0.756–0.793 |
| Equal swap | auto / 0 B / 1.000 | dag | 3 | 0.008 | 0.002 | 0.089 | 3.578 | 3.579 | 3.579–3.580 | 4.218 | 4.069 | 4.067–4.090 |
| Equal swap | auto / 4,096 B / 1.000 | dag | 3 | 0.007 | 0.001 | 0.087 | 3.579 | 3.580 | 3.580–3.691 | 4.271 | 4.093 | 4.073–4.408 |
| Equal swap | auto / 4,096 B / 2.000 | dag | 3 | 0.008 | 0.002 | 0.091 | 3.580 | 3.579 | 3.579–3.718 | 4.234 | 4.085 | 4.063–4.277 |
| Equal swap | auto / 65,536 B / 1.250 | dag | 3 | 0.007 | 0.002 | 0.089 | 3.803 | 3.580 | 3.579–3.580 | 4.508 | 4.075 | 4.061–4.092 |
| Equal swap | auto / 1,048,576 B / 2.000 | dag | 3 | 0.007 | 0.002 | 0.089 | 3.579 | 3.579 | 3.579–3.579 | 4.289 | 4.107 | 4.087–4.122 |
| Gaps 64 | auto / 0 B / 1.000 | waves | 3 | 0.169 | 6.407 | 12.619 | 40.511 | 44.796 | 44.001–45.353 | 67.615 | 68.633 | 68.055–70.007 |
| Gaps 64 | auto / 4,096 B / 1.000 | waves | 3 | 0.196 | 6.558 | 12.682 | 37.741 | 44.341 | 35.724–45.271 | 62.664 | 68.472 | 60.212–69.659 |
| Gaps 64 | auto / 4,096 B / 2.000 | waves | 3 | 0.139 | 6.376 | 12.591 | 30.732 | 44.250 | 43.987–45.479 | 53.967 | 68.009 | 67.844–69.922 |
| Gaps 64 | auto / 65,536 B / 1.250 | waves | 3 | 0.160 | 6.462 | 12.808 | 28.669 | 42.922 | 42.653–43.838 | 52.312 | 67.373 | 67.235–67.986 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | waves | 3 | 0.162 | 6.400 | 12.585 | 32.734 | 44.235 | 43.844–44.788 | 56.902 | 68.238 | 68.068–69.036 |
| Left shift 4096 B | auto / 0 B / 1.000 | waves | 3 | 0.007 | 0.004 | 0.044 | 14.338 | 14.987 | 14.968–14.992 | 15.022 | 15.386 | 15.382–15.410 |
| Left shift 4096 B | auto / 4,096 B / 1.000 | waves | 3 | 0.007 | 0.004 | 0.043 | 16.518 | 15.042 | 15.008–15.689 | 17.163 | 15.438 | 15.428–16.107 |
| Left shift 4096 B | auto / 4,096 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.043 | 62.830 | 40.485 | 40.484–40.488 | 63.818 | 40.924 | 40.905–41.201 |
| Left shift 4096 B | auto / 65,536 B / 1.250 | waves | 3 | 0.007 | 0.004 | 0.044 | 10.533 | 10.529 | 10.526–10.531 | 11.181 | 10.938 | 10.936–10.950 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.044 | 0.906 | 1.074 | 1.073–1.259 | 1.473 | 1.433 | 1.419–1.618 |
| Near-equal swap | auto / 4,096 B / 2.000 | dag | 3 | 0.008 | 1.066 | 0.090 | 188.114 | 179.351 | 172.736–181.419 | 192.471 | 181.498 | 174.602–184.147 |
| Near-equal swap | auto / 65,536 B / 1.250 | dag | 3 | 0.008 | 0.017 | 0.092 | 61.160 | 37.884 | 35.617–38.014 | 63.466 | 38.431 | 36.168–38.858 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.008 | 0.021 | 0.112 | 1.785 | 2.274 | 1.995–2.607 | 2.688 | 2.793 | 2.428–3.074 |
| Near-equal swap, small | auto / 0 B / 1.000 | dag | 3 | 0.007 | 0.002 | 0.073 | 466.059 | 448.869 | 436.399–457.103 | 467.872 | 449.562 | 437.037–457.605 |
| Near-equal swap, small | auto / 4,096 B / 1.000 | dag | 3 | 0.007 | 0.002 | 0.051 | 488.278 | 448.869 | 436.401–457.107 | 490.437 | 449.605 | 436.970–457.688 |
| Near-equal swap, small | auto / 4,096 B / 2.000 | snapshot | 3 | 0.002 | 0.010 | 0.042 | 0.278 | 0.276 | 0.276–0.276 | 0.667 | 0.648 | 0.534–0.654 |
| Near-equal swap, small | auto / 65,536 B / 1.250 | dag | 3 | 0.002 | 0.004 | 0.034 | 0.285 | 0.248 | 0.247–0.250 | 1.721 | 0.497 | 0.478–0.589 |
| Near-equal swap, small | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.002 | 0.002 | 0.021 | 0.055 | 0.055 | 0.055–0.055 | 0.248 | 0.224 | 0.218–0.225 |
| Right shift 4096 B | auto / 0 B / 1.000 | waves | 3 | 0.007 | 0.004 | 0.045 | 8.896 | 9.193 | 9.191–9.193 | 9.462 | 9.538 | 9.532–9.540 |
| Right shift 4096 B | auto / 4,096 B / 1.000 | waves | 3 | 0.008 | 0.004 | 0.044 | 12.435 | 12.457 | 12.443–13.796 | 13.040 | 12.831 | 12.810–14.187 |
| Right shift 4096 B | auto / 4,096 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.043 | 57.425 | 40.492 | 40.485–40.496 | 58.384 | 41.134 | 40.925–41.135 |
| Right shift 4096 B | auto / 65,536 B / 1.250 | waves | 3 | 0.007 | 0.004 | 0.044 | 10.025 | 10.276 | 10.249–10.328 | 10.754 | 10.705 | 10.668–10.757 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.047 | 0.869 | 0.962 | 0.870–0.982 | 1.461 | 1.312 | 1.213–1.387 |
| Three blocks | auto / 4,096 B / 2.000 | snapshot | 3 | 0.008 | 0.894 | 1.034 | 38.839 | 39.077 | 39.063–39.085 | 44.533 | 41.714 | 41.452–41.834 |
| Three blocks | auto / 65,536 B / 1.250 | snapshot | 3 | 0.008 | 0.077 | 0.161 | 2.166 | 3.004 | 2.522–3.267 | 3.409 | 3.591 | 3.086–3.860 |
| Three blocks | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.008 | 0.025 | 0.062 | 1.454 | 1.731 | 1.557–2.008 | 2.029 | 2.139 | 1.964–2.442 |

</details>

<details>
<summary>Arc A770 host timing ranges (ms)</summary>

| Layout | Profile / grant / WA limit | Plan first | Plan min–max | Schedule first | Schedule min–max | Record first | Record min–max |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 512 | auto / 0 B / 1.000 | 0.249 | 0.093–0.119 | 0.038 | 0.037–0.038 | 1.470 | 0.221–0.260 |
| Aligned 256 seed 512 | auto / 4,096 B / 1.000 | 0.258 | 0.095–0.119 | 0.038 | 0.038–0.038 | 1.475 | 0.200–0.211 |
| Aligned 256 seed 512 | auto / 4,096 B / 2.000 | 0.262 | 0.078–0.113 | 1.785 | 1.021–1.076 | 0.466 | 0.197–0.289 |
| Aligned 256 seed 512 | auto / 65,536 B / 1.250 | 0.250 | 0.090–0.122 | 1.128 | 0.718–0.814 | 0.494 | 0.224–0.251 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | 0.246 | 0.076–0.129 | 1.093 | 0.648–0.702 | 0.662 | 0.367–0.390 |
| Coprime rotation | auto / 4,096 B / 2.000 | 0.018 | 0.004–0.007 | 0.268 | 0.141–0.153 | 1.254 | 0.653–0.674 |
| Coprime rotation | auto / 65,536 B / 1.250 | 0.021 | 0.004–0.008 | 0.014 | 0.010–0.014 | 1.085 | 0.044–0.066 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 0.022 | 0.005–0.009 | 0.014 | 0.011–0.017 | 0.218 | 0.033–0.048 |
| Equal swap | auto / 0 B / 1.000 | 0.008 | 0.007–0.008 | 0.001 | 0.001–0.002 | 0.249 | 0.088–0.089 |
| Equal swap | auto / 4,096 B / 1.000 | 0.020 | 0.007–0.007 | 0.001 | 0.001–0.002 | 0.264 | 0.087–0.090 |
| Equal swap | auto / 4,096 B / 2.000 | 0.010 | 0.007–0.008 | 0.002 | 0.001–0.002 | 0.253 | 0.088–0.094 |
| Equal swap | auto / 65,536 B / 1.250 | 0.024 | 0.007–0.007 | 0.002 | 0.001–0.002 | 0.255 | 0.084–0.089 |
| Equal swap | auto / 1,048,576 B / 2.000 | 0.010 | 0.007–0.007 | 0.002 | 0.001–0.002 | 0.286 | 0.087–0.095 |
| Gaps 64 | auto / 0 B / 1.000 | 0.822 | 0.162–0.212 | 6.402 | 6.376–6.508 | 13.653 | 12.573–12.826 |
| Gaps 64 | auto / 4,096 B / 1.000 | 0.284 | 0.176–0.197 | 6.428 | 6.536–6.567 | 13.171 | 12.619–12.698 |
| Gaps 64 | auto / 4,096 B / 2.000 | 0.154 | 0.138–0.164 | 6.377 | 6.362–6.394 | 12.586 | 12.567–12.601 |
| Gaps 64 | auto / 65,536 B / 1.250 | 0.174 | 0.144–0.207 | 6.548 | 6.417–6.612 | 12.689 | 12.599–12.965 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 0.420 | 0.144–0.167 | 6.447 | 6.364–6.517 | 12.754 | 12.581–12.701 |
| Left shift 4096 B | auto / 0 B / 1.000 | 0.019 | 0.007–0.007 | 0.004 | 0.004–0.009 | 0.268 | 0.042–0.044 |
| Left shift 4096 B | auto / 4,096 B / 1.000 | 0.009 | 0.007–0.008 | 0.018 | 0.004–0.004 | 0.257 | 0.042–0.045 |
| Left shift 4096 B | auto / 4,096 B / 2.000 | 0.022 | 0.007–0.008 | 0.004 | 0.004–0.004 | 0.262 | 0.043–0.044 |
| Left shift 4096 B | auto / 65,536 B / 1.250 | 0.018 | 0.007–0.008 | 0.004 | 0.004–0.004 | 0.274 | 0.042–0.047 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 0.009 | 0.006–0.007 | 0.013 | 0.004–0.004 | 0.288 | 0.043–0.044 |
| Near-equal swap | auto / 4,096 B / 2.000 | 0.012 | 0.007–0.008 | 2.234 | 1.055–1.896 | 1.041 | 0.085–0.092 |
| Near-equal swap | auto / 65,536 B / 1.250 | 0.013 | 0.007–0.009 | 0.027 | 0.017–0.019 | 1.120 | 0.089–0.108 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | 0.024 | 0.008–0.008 | 0.020 | 0.020–0.021 | 0.296 | 0.111–0.114 |
| Near-equal swap, small | auto / 0 B / 1.000 | 0.007 | 0.006–0.008 | 0.002 | 0.002–0.002 | 1.003 | 0.072–0.077 |
| Near-equal swap, small | auto / 4,096 B / 1.000 | 0.010 | 0.006–0.007 | 0.002 | 0.002–0.002 | 1.009 | 0.051–0.069 |
| Near-equal swap, small | auto / 4,096 B / 2.000 | 0.006 | 0.002–0.002 | 0.016 | 0.010–0.011 | 0.154 | 0.042–0.044 |
| Near-equal swap, small | auto / 65,536 B / 1.250 | 0.011 | 0.002–0.002 | 0.008 | 0.004–0.004 | 1.006 | 0.033–0.036 |
| Near-equal swap, small | auto / 1,048,576 B / 2.000 | 0.006 | 0.002–0.002 | 0.009 | 0.002–0.002 | 0.032 | 0.021–0.023 |
| Right shift 4096 B | auto / 0 B / 1.000 | 0.019 | 0.007–0.007 | 0.004 | 0.004–0.004 | 0.288 | 0.044–0.055 |
| Right shift 4096 B | auto / 4,096 B / 1.000 | 0.017 | 0.008–0.008 | 0.004 | 0.004–0.004 | 0.279 | 0.044–0.045 |
| Right shift 4096 B | auto / 4,096 B / 2.000 | 0.017 | 0.007–0.008 | 0.004 | 0.004–0.004 | 0.258 | 0.041–0.043 |
| Right shift 4096 B | auto / 65,536 B / 1.250 | 0.020 | 0.007–0.007 | 0.005 | 0.004–0.004 | 0.294 | 0.044–0.045 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 0.010 | 0.007–0.007 | 0.012 | 0.004–0.005 | 0.293 | 0.046–0.049 |
| Three blocks | auto / 4,096 B / 2.000 | 0.019 | 0.008–0.008 | 1.559 | 0.891–0.895 | 1.921 | 1.028–1.039 |
| Three blocks | auto / 65,536 B / 1.250 | 0.012 | 0.008–0.009 | 0.114 | 0.076–0.078 | 0.318 | 0.156–0.165 |
| Three blocks | auto / 1,048,576 B / 2.000 | 0.012 | 0.008–0.009 | 0.026 | 0.024–0.025 | 0.253 | 0.061–0.064 |

</details>

<details>
<summary>Arc A770 traffic and scratch</summary>

| Layout | Profile / grant / WA limit | Route | Reason / fallback | Moved B | Managed B | Scratch writes B | Peak scratch B | Managed WA | Total WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 512 | auto / 0 B / 1.000 | dag | closed_only | 22,892,544 | 22,892,544 | 0 | 0 | 1.000000 | 1.000000 |
| Aligned 256 seed 512 | auto / 4,096 B / 1.000 | dag | closed_only | 22,892,544 | 22,892,544 | 0 | 0 | 1.000000 | 1.000000 |
| Aligned 256 seed 512 | auto / 4,096 B / 2.000 | snapshot | snapshot | 22,892,544 | 22,892,544 | 36,864 | 4,096 | 1.000000 | 1.001610 |
| Aligned 256 seed 512 | auto / 65,536 B / 1.250 | reuse | reuse | 22,892,544 | 25,120,768 | 2,322,432 | 59,948 | 1.097334 | 1.198783 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | reuse | reuse | 22,892,544 | 28,733,440 | 6,909,952 | 1,040,384 | 1.255144 | 1.556987 |
| Coprime rotation | auto / 4,096 B / 2.000 | snapshot | snapshot | 16,777,212 | 16,777,212 | 8,388,604 | 4,096 | 1.000000 | 1.500000 |
| Coprime rotation | auto / 65,536 B / 1.250 | dag | program_write_limit | 16,777,212 | 16,777,212 | 65,536 | 65,536 | 1.000000 | 1.003906 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 16,777,212 | 16,777,212 | 8,388,608 | 1,048,576 | 1.000000 | 1.500000 |
| Equal swap | auto / 0 B / 1.000 | dag | closed_only | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | auto / 4,096 B / 1.000 | dag | closed_only | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | auto / 4,096 B / 2.000 | dag | closed_only | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | auto / 65,536 B / 1.250 | dag | closed_only | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Equal swap | auto / 1,048,576 B / 2.000 | dag | closed_only | 134,217,728 | 134,217,728 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | auto / 0 B / 1.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | auto / 4,096 B / 1.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | auto / 4,096 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | auto / 65,536 B / 1.250 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Left shift 4096 B | auto / 0 B / 1.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Left shift 4096 B | auto / 4,096 B / 1.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Left shift 4096 B | auto / 4,096 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 4,096 | 4,096 | 1.000000 | 1.000061 |
| Left shift 4096 B | auto / 65,536 B / 1.250 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 65,536 | 65,536 | 1.000000 | 1.000977 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Near-equal swap | auto / 4,096 B / 2.000 | dag | program_command_limit | 134,217,732 | 134,217,732 | 4,096 | 4,096 | 1.000000 | 1.000031 |
| Near-equal swap | auto / 65,536 B / 1.250 | dag | program_write_limit | 134,217,732 | 134,217,732 | 65,508 | 65,508 | 1.000000 | 1.000488 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 134,217,732 | 134,217,732 | 67,108,868 | 1,048,576 | 1.000000 | 1.500000 |
| Near-equal swap, small | auto / 0 B / 1.000 | dag | closed_only | 262,148 | 262,148 | 0 | 0 | 1.000000 | 1.000000 |
| Near-equal swap, small | auto / 4,096 B / 1.000 | dag | closed_only | 262,148 | 262,148 | 0 | 0 | 1.000000 | 1.000000 |
| Near-equal swap, small | auto / 4,096 B / 2.000 | snapshot | snapshot | 262,148 | 262,148 | 131,072 | 4,096 | 1.000000 | 1.499992 |
| Near-equal swap, small | auto / 65,536 B / 1.250 | dag | program_write_limit | 262,148 | 262,148 | 52,432 | 52,432 | 1.000000 | 1.200009 |
| Near-equal swap, small | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 262,148 | 262,148 | 262,148 | 262,148 | 1.000000 | 2.000000 |
| Right shift 4096 B | auto / 0 B / 1.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Right shift 4096 B | auto / 4,096 B / 1.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Right shift 4096 B | auto / 4,096 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 4,096 | 4,096 | 1.000000 | 1.000061 |
| Right shift 4096 B | auto / 65,536 B / 1.250 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 65,536 | 65,536 | 1.000000 | 1.000977 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Three blocks | auto / 4,096 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 4,096 | 1.000000 | 1.090909 |
| Three blocks | auto / 65,536 B / 1.250 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 65,536 | 1.000000 | 1.090909 |
| Three blocks | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |

</details>

<details>
<summary>Arc A770 movement commands</summary>

| Layout | Profile / grant / WA limit | Logical transfers | Move cmds | Copy cmds | Copy regions | Dispatches | Barriers | Command bound | Chains | Waves |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 512 | auto / 0 B / 1.000 | 5,723,136 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Aligned 256 seed 512 | auto / 4,096 B / 1.000 | 5,723,136 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Aligned 256 seed 512 | auto / 4,096 B / 2.000 | 5,598 | 401 | 0 | 0 | 401 | 402 | 401 | 401 | 0 |
| Aligned 256 seed 512 | auto / 65,536 B / 1.250 | 3,991 | 433 | 34 | 34 | 399 | 420 | 433 | 399 | 0 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | 3,043 | 625 | 165 | 165 | 460 | 485 | 625 | 460 | 0 |
| Coprime rotation | auto / 4,096 B / 2.000 | 6,154 | 2,053 | 3 | 3 | 2,050 | 2,053 | 2,053 | 2,050 | 0 |
| Coprime rotation | auto / 65,536 B / 1.250 | 4,210,687 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 29 | 13 | 5 | 7 | 8 | 12 | 13 | 8 | 0 |
| Equal swap | auto / 0 B / 1.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Equal swap | auto / 4,096 B / 1.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Equal swap | auto / 4,096 B / 2.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Equal swap | auto / 65,536 B / 1.250 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Equal swap | auto / 1,048,576 B / 2.000 | 33,554,432 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Gaps 64 | auto / 0 B / 1.000 | 9,033 | 9,033 | 9,033 | 9,092 | 0 | 505 | 9,033 | 0 | 496 |
| Gaps 64 | auto / 4,096 B / 1.000 | 9,033 | 9,033 | 9,033 | 9,092 | 0 | 505 | 9,033 | 0 | 496 |
| Gaps 64 | auto / 4,096 B / 2.000 | 9,033 | 9,033 | 9,033 | 9,092 | 0 | 505 | 9,033 | 0 | 496 |
| Gaps 64 | auto / 65,536 B / 1.250 | 9,033 | 9,033 | 9,033 | 9,092 | 0 | 505 | 9,033 | 0 | 496 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 9,033 | 9,033 | 9,033 | 9,092 | 0 | 505 | 9,033 | 0 | 496 |
| Left shift 4096 B | auto / 0 B / 1.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Left shift 4096 B | auto / 4,096 B / 1.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Left shift 4096 B | auto / 4,096 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Left shift 4096 B | auto / 65,536 B / 1.250 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Near-equal swap | auto / 4,096 B / 2.000 | 33,555,457 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Near-equal swap | auto / 65,536 B / 1.250 | 33,570,810 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | 197 | 69 | 5 | 7 | 64 | 68 | 69 | 64 | 0 |
| Near-equal swap, small | auto / 0 B / 1.000 | 65,537 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Near-equal swap, small | auto / 4,096 B / 1.000 | 65,537 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 0 |
| Near-equal swap, small | auto / 4,096 B / 2.000 | 103 | 39 | 5 | 5 | 34 | 39 | 39 | 34 | 0 |
| Near-equal swap, small | auto / 65,536 B / 1.250 | 78,645 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Near-equal swap, small | auto / 1,048,576 B / 2.000 | 4 | 4 | 4 | 6 | 0 | 3 | 4 | 0 | 0 |
| Right shift 4096 B | auto / 0 B / 1.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Right shift 4096 B | auto / 4,096 B / 1.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Right shift 4096 B | auto / 4,096 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Right shift 4096 B | auto / 65,536 B / 1.250 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Three blocks | auto / 4,096 B / 2.000 | 32,861 | 2,743 | 4 | 4 | 2,739 | 2,743 | 2,743 | 2,739 | 0 |
| Three blocks | auto / 65,536 B / 1.250 | 2,069 | 177 | 4 | 4 | 173 | 177 | 177 | 173 | 0 |
| Three blocks | auto / 1,048,576 B / 2.000 | 149 | 17 | 4 | 7 | 13 | 17 | 17 | 13 | 0 |

</details>

<details>
<summary>Arc A770 schedule counters</summary>

| Layout | Profile / grant / WA limit | Program calls | Blocked repeats | DAG workers | Metadata B |
| --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 512 | auto / 0 B / 1.000 | 0 | 0 | 9,216 | 256,016 |
| Aligned 256 seed 512 | auto / 4,096 B / 1.000 | 0 | 0 | 9,216 | 256,016 |
| Aligned 256 seed 512 | auto / 4,096 B / 2.000 | 5,598 | 0 | 0 | 0 |
| Aligned 256 seed 512 | auto / 65,536 B / 1.250 | 3,991 | 1 | 0 | 0 |
| Aligned 256 seed 512 | auto / 1,048,576 B / 2.000 | 3,043 | 1 | 0 | 0 |
| Coprime rotation | auto / 4,096 B / 2.000 | 6,154 | 2,049 | 0 | 0 |
| Coprime rotation | auto / 65,536 B / 1.250 | 0 | 0 | 16,384 | 664 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 29 | 8 | 0 | 0 |
| Equal swap | auto / 0 B / 1.000 | 0 | 0 | 16,777,216 | 328 |
| Equal swap | auto / 4,096 B / 1.000 | 0 | 0 | 16,777,216 | 328 |
| Equal swap | auto / 4,096 B / 2.000 | 0 | 0 | 16,777,216 | 328 |
| Equal swap | auto / 65,536 B / 1.250 | 0 | 0 | 16,777,216 | 328 |
| Equal swap | auto / 1,048,576 B / 2.000 | 0 | 0 | 16,777,216 | 328 |
| Gaps 64 | auto / 0 B / 1.000 | 0 | 0 | 0 | 0 |
| Gaps 64 | auto / 4,096 B / 1.000 | 0 | 0 | 0 | 0 |
| Gaps 64 | auto / 4,096 B / 2.000 | 0 | 0 | 0 | 0 |
| Gaps 64 | auto / 65,536 B / 1.250 | 0 | 0 | 0 | 0 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 0 B / 1.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 4,096 B / 1.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 4,096 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 65,536 B / 1.250 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Near-equal swap | auto / 4,096 B / 2.000 | 0 | 0 | 1,024 | 664 |
| Near-equal swap | auto / 65,536 B / 1.250 | 0 | 0 | 16,377 | 664 |
| Near-equal swap | auto / 1,048,576 B / 2.000 | 197 | 64 | 0 | 0 |
| Near-equal swap, small | auto / 0 B / 1.000 | 0 | 0 | 1 | 664 |
| Near-equal swap, small | auto / 4,096 B / 1.000 | 0 | 0 | 1 | 664 |
| Near-equal swap, small | auto / 4,096 B / 2.000 | 103 | 32 | 0 | 0 |
| Near-equal swap, small | auto / 65,536 B / 1.250 | 0 | 0 | 13,108 | 664 |
| Near-equal swap, small | auto / 1,048,576 B / 2.000 | 4 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 0 B / 1.000 | 0 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 4,096 B / 1.000 | 0 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 4,096 B / 2.000 | 0 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 65,536 B / 1.250 | 0 | 0 | 0 | 0 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Three blocks | auto / 4,096 B / 2.000 | 32,861 | 2,736 | 0 | 0 |
| Three blocks | auto / 65,536 B / 1.250 | 2,069 | 170 | 0 | 0 |
| Three blocks | auto / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |

</details>

### Optimization ablations

<details>
<summary>RTX 5060 Ti timings (ms)</summary>

| Layout | Profile / grant / WA limit | Route | Trials | Plan med. | Schedule med. | Record med. | GPU first | GPU med. | GPU min–max | Total first | Total med. | Total min–max |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | reuse | 3 | 0.084 | 0.662 | 0.828 | 0.956 | 0.955 | 0.948–0.960 | 2.607 | 2.587 | 2.559–2.596 |
| Aligned 256 seed 20261226 | fixed / 1,048,576 B / 2.000 | reuse | 3 | 0.089 | 0.630 | 0.685 | 0.861 | 0.852 | 0.851–0.853 | 49.095 | 2.312 | 2.312–2.321 |
| Aligned 256 seed 20261226 | no-chain / 1,048,576 B / 2.000 | reuse | 3 | 0.079 | 0.651 | 1.172 | 2.472 | 2.467 | 2.467–2.468 | 4.511 | 4.473 | 4.471–4.497 |
| Aligned 256 seed 20261226 | no-block / 1,048,576 B / 2.000 | reuse | 3 | 0.096 | 0.668 | 0.817 | 0.958 | 0.958 | 0.956–0.965 | 2.760 | 2.603 | 2.558–2.613 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.003 | 0.012 | 0.230 | 0.078 | 0.080 | 0.078–0.080 | 0.378 | 0.369 | 0.369–0.371 |
| Coprime rotation | no-block / 1,048,576 B / 2.000 | dag | 3 | 0.003 | 0.009 | 0.353 | 1.619 | 1.630 | 1.621–1.634 | 111.474 | 2.043 | 2.028–2.066 |
| Coprime rotation | no-boundary / 1,048,576 B / 2.000 | snapshot | 3 | 0.004 | 0.013 | 0.236 | 0.080 | 0.079 | 0.079–0.080 | 8.735 | 0.379 | 0.370–0.394 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | waves | 3 | 0.135 | 6.387 | 1.822 | 6.424 | 6.418 | 6.410–6.427 | 16.933 | 14.819 | 14.812–14.915 |
| Gaps 64 | no-chain / 1,048,576 B / 2.000 | waves | 3 | 0.143 | 6.386 | 1.822 | 6.418 | 6.408 | 6.393–6.560 | 14.948 | 14.818 | 14.790–15.316 |
| Gaps 64 | no-boundary / 1,048,576 B / 2.000 | waves | 3 | 0.144 | 6.419 | 1.818 | 6.402 | 6.428 | 6.407–6.449 | 14.799 | 14.883 | 14.811–14.976 |
| Gaps 64 | logical-limit / 1,048,576 B / 2.000 | waves | 3 | 0.143 | 6.387 | 1.825 | 6.428 | 6.400 | 6.399–6.419 | 15.266 | 14.830 | 14.783–15.050 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.225 | 0.324 | 0.325 | 0.322–0.327 | 39.527 | 0.598 | 0.597–0.601 |
| Left shift 4096 B | no-boundary / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.221 | 5.236 | 5.249 | 5.247–5.258 | 5.517 | 5.519 | 5.518–5.531 |
| Random 1024 | auto / 1,048,576 B / 2.000 | reuse | 3 | 0.974 | 13.885 | 8.485 | 32.079 | 31.740 | 31.734–31.746 | 77.039 | 55.326 | 54.636–55.420 |
| Random 1024 | fixed / 1,048,576 B / 2.000 | dag | 3 | 0.982 | 10.215 | 1.784 | 6,032.619 | 6,071.678 | 6,052.659–6,078.444 | 6,167.045 | 6,085.171 | 6,065.678–6,091.953 |
| Random 1024 | no-chain / 1,048,576 B / 2.000 | dag | 3 | 0.967 | 16.575 | 3.169 | 6,060.768 | 6,079.353 | 6,059.898–6,083.012 | 6,083.315 | 6,100.511 | 6,081.139–6,102.857 |
| Random 1024 | logical-limit / 1,048,576 B / 2.000 | dag | 3 | 0.989 | 14.819 | 3.140 | 6,071.454 | 6,060.279 | 6,028.011–6,069.653 | 6,095.303 | 6,080.193 | 6,047.037–6,089.107 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.238 | 0.322 | 0.325 | 0.324–0.325 | 38.391 | 0.610 | 0.609–0.633 |
| Right shift 4096 B | no-boundary / 1,048,576 B / 2.000 | waves | 3 | 0.008 | 0.004 | 0.229 | 3.798 | 3.800 | 3.799–3.802 | 4.077 | 4.086 | 4.075–4.086 |
| Three blocks | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.010 | 0.028 | 0.290 | 0.735 | 0.734 | 0.733–0.734 | 1.106 | 1.122 | 1.105–1.989 |
| Three blocks | fixed / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.028 | 0.284 | 0.758 | 0.734 | 0.734–0.734 | 1.122 | 1.103 | 1.099–1.123 |
| Three blocks | no-chain / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.027 | 0.348 | 1.321 | 1.324 | 1.321–1.328 | 1.764 | 1.759 | 1.751–1.764 |
| Three blocks | no-block / 1,048,576 B / 2.000 | dag | 3 | 0.009 | 0.018 | 0.449 | 23.866 | 23.866 | 23.841–23.892 | 134.024 | 24.376 | 24.368–24.488 |
| Three blocks | no-boundary / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.028 | 0.288 | 0.737 | 0.738 | 0.736–0.741 | 1.102 | 1.109 | 1.100–1.119 |
| Three blocks | logical-limit / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.029 | 0.287 | 0.734 | 0.735 | 0.733–0.736 | 9.629 | 1.109 | 1.101–1.124 |

</details>

<details>
<summary>RTX 5060 Ti host timing ranges (ms)</summary>

| Layout | Profile / grant / WA limit | Plan first | Plan min–max | Schedule first | Schedule min–max | Record first | Record min–max |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | 0.086 | 0.081–0.089 | 0.673 | 0.661–0.666 | 0.834 | 0.799–0.832 |
| Aligned 256 seed 20261226 | fixed / 1,048,576 B / 2.000 | 0.220 | 0.082–0.091 | 1.064 | 0.630–0.644 | 46.855 | 0.683–0.686 |
| Aligned 256 seed 20261226 | no-chain / 1,048,576 B / 2.000 | 0.107 | 0.078–0.082 | 0.660 | 0.648–0.658 | 1.187 | 1.171–1.184 |
| Aligned 256 seed 20261226 | no-block / 1,048,576 B / 2.000 | 0.102 | 0.089–0.103 | 0.737 | 0.653–0.669 | 0.903 | 0.800–0.823 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 0.007 | 0.003–0.005 | 0.018 | 0.012–0.015 | 0.237 | 0.230–0.237 |
| Coprime rotation | no-block / 1,048,576 B / 2.000 | 0.007 | 0.003–0.004 | 0.010 | 0.009–0.009 | 109.761 | 0.353–0.382 |
| Coprime rotation | no-boundary / 1,048,576 B / 2.000 | 0.007 | 0.003–0.007 | 0.017 | 0.012–0.018 | 8.557 | 0.230–0.256 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 0.709 | 0.134–0.165 | 6.376 | 6.383–6.388 | 3.348 | 1.819–1.870 |
| Gaps 64 | no-chain / 1,048,576 B / 2.000 | 0.142 | 0.132–0.166 | 6.391 | 6.380–6.457 | 1.919 | 1.821–2.050 |
| Gaps 64 | no-boundary / 1,048,576 B / 2.000 | 0.135 | 0.142–0.147 | 6.385 | 6.379–6.428 | 1.813 | 1.814–1.903 |
| Gaps 64 | logical-limit / 1,048,576 B / 2.000 | 0.146 | 0.137–0.240 | 6.483 | 6.367–6.465 | 2.127 | 1.810–1.883 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 0.014 | 0.007–0.007 | 0.004 | 0.003–0.004 | 39.115 | 0.223–0.229 |
| Left shift 4096 B | no-boundary / 1,048,576 B / 2.000 | 0.007 | 0.007–0.007 | 0.004 | 0.004–0.004 | 0.229 | 0.220–0.224 |
| Random 1024 | auto / 1,048,576 B / 2.000 | 3.381 | 0.964–0.975 | 16.377 | 13.317–14.037 | 25.024 | 8.438–8.581 |
| Random 1024 | fixed / 1,048,576 B / 2.000 | 3.925 | 0.981–0.985 | 17.454 | 10.158–10.224 | 112.868 | 1.741–1.836 |
| Random 1024 | no-chain / 1,048,576 B / 2.000 | 2.110 | 0.967–0.983 | 16.809 | 15.626–16.647 | 3.193 | 3.119–3.172 |
| Random 1024 | logical-limit / 1,048,576 B / 2.000 | 1.022 | 0.970–1.000 | 18.421 | 14.727–15.571 | 3.948 | 3.137–3.194 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 0.022 | 0.007–0.007 | 0.004 | 0.003–0.004 | 37.966 | 0.234–0.258 |
| Right shift 4096 B | no-boundary / 1,048,576 B / 2.000 | 0.007 | 0.007–0.008 | 0.004 | 0.004–0.004 | 0.227 | 0.223–0.233 |
| Three blocks | auto / 1,048,576 B / 2.000 | 0.010 | 0.009–0.010 | 0.029 | 0.027–0.040 | 0.287 | 0.287–1.172 |
| Three blocks | fixed / 1,048,576 B / 2.000 | 0.009 | 0.009–0.010 | 0.028 | 0.027–0.028 | 0.281 | 0.282–0.286 |
| Three blocks | no-chain / 1,048,576 B / 2.000 | 0.010 | 0.009–0.010 | 0.028 | 0.027–0.028 | 0.356 | 0.342–0.349 |
| Three blocks | no-block / 1,048,576 B / 2.000 | 0.023 | 0.009–0.010 | 0.014 | 0.017–0.018 | 110.028 | 0.431–0.451 |
| Three blocks | no-boundary / 1,048,576 B / 2.000 | 0.010 | 0.009–0.010 | 0.028 | 0.027–0.029 | 0.281 | 0.282–0.296 |
| Three blocks | logical-limit / 1,048,576 B / 2.000 | 0.008 | 0.009–0.010 | 0.029 | 0.029–0.029 | 8.798 | 0.283–0.303 |

</details>

<details>
<summary>RTX 5060 Ti traffic and scratch</summary>

| Layout | Profile / grant / WA limit | Route | Reason / fallback | Moved B | Managed B | Scratch writes B | Peak scratch B | Managed WA | Total WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | reuse | reuse | 22,925,312 | 29,597,696 | 7,761,920 | 1,048,576 | 1.291049 | 1.629623 |
| Aligned 256 seed 20261226 | fixed / 1,048,576 B / 2.000 | reuse | reuse | 22,925,312 | 26,189,824 | 4,354,048 | 1,048,576 | 1.142398 | 1.332321 |
| Aligned 256 seed 20261226 | no-chain / 1,048,576 B / 2.000 | reuse | reuse | 22,925,312 | 29,597,696 | 7,761,920 | 1,048,576 | 1.291049 | 1.629623 |
| Aligned 256 seed 20261226 | no-block / 1,048,576 B / 2.000 | reuse | reuse | 22,925,312 | 29,597,696 | 7,761,920 | 1,048,576 | 1.291049 | 1.629623 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 16,777,212 | 16,777,212 | 8,388,608 | 1,048,576 | 1.000000 | 1.500000 |
| Coprime rotation | no-block / 1,048,576 B / 2.000 | dag | program_transfer_limit | 16,777,212 | 16,777,212 | 1,048,576 | 1,048,576 | 1.000000 | 1.062500 |
| Coprime rotation | no-boundary / 1,048,576 B / 2.000 | snapshot | snapshot | 16,777,212 | 16,777,212 | 8,388,608 | 1,048,576 | 1.000000 | 1.500000 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | no-chain / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | no-boundary / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | logical-limit / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Left shift 4096 B | no-boundary / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Random 1024 | auto / 1,048,576 B / 2.000 | reuse | reuse | 2,220,906,456 | 2,732,926,944 | 512,937,128 | 917,504 | 1.230546 | 1.461504 |
| Random 1024 | fixed / 1,048,576 B / 2.000 | dag | program_transfer_limit | 2,220,906,456 | 2,220,906,456 | 1,048,108 | 1,048,108 | 1.000000 | 1.000472 |
| Random 1024 | no-chain / 1,048,576 B / 2.000 | dag | program_command_limit | 2,220,906,456 | 2,220,906,456 | 1,048,108 | 1,048,108 | 1.000000 | 1.000472 |
| Random 1024 | logical-limit / 1,048,576 B / 2.000 | dag | program_logical_command_limit | 2,220,906,456 | 2,220,906,456 | 1,048,108 | 1,048,108 | 1.000000 | 1.000472 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Right shift 4096 B | no-boundary / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Three blocks | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |
| Three blocks | fixed / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |
| Three blocks | no-chain / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |
| Three blocks | no-block / 1,048,576 B / 2.000 | dag | program_transfer_limit | 123,033,016 | 123,033,016 | 1,042,656 | 1,042,656 | 1.000000 | 1.008475 |
| Three blocks | no-boundary / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |
| Three blocks | logical-limit / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |

</details>

<details>
<summary>RTX 5060 Ti movement commands</summary>

| Layout | Profile / grant / WA limit | Logical transfers | Move cmds | Copy cmds | Copy regions | Dispatches | Barriers | Command bound | Chains | Waves |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | 2,917 | 505 | 39 | 190 | 466 | 507 | 656 | 464 | 0 |
| Aligned 256 seed 20261226 | fixed / 1,048,576 B / 2.000 | 3,025 | 395 | 21 | 157 | 374 | 397 | 531 | 372 | 0 |
| Aligned 256 seed 20261226 | no-chain / 1,048,576 B / 2.000 | 2,917 | 2,741 | 2,739 | 2,916 | 2 | 2,652 | 2,918 | 0 | 0 |
| Aligned 256 seed 20261226 | no-block / 1,048,576 B / 2.000 | 2,917 | 505 | 39 | 190 | 466 | 507 | 656 | 464 | 0 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 29 | 11 | 3 | 5 | 8 | 12 | 13 | 8 | 0 |
| Coprime rotation | no-block / 1,048,576 B / 2.000 | 4,456,447 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Coprime rotation | no-boundary / 1,048,576 B / 2.000 | 29 | 11 | 3 | 5 | 8 | 12 | 13 | 8 | 0 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 9,033 | 496 | 496 | 9,033 | 0 | 497 | 9,033 | 0 | 496 |
| Gaps 64 | no-chain / 1,048,576 B / 2.000 | 9,033 | 496 | 496 | 9,033 | 0 | 497 | 9,033 | 0 | 496 |
| Gaps 64 | no-boundary / 1,048,576 B / 2.000 | 9,033 | 496 | 496 | 9,033 | 0 | 497 | 9,033 | 0 | 496 |
| Gaps 64 | logical-limit / 1,048,576 B / 2.000 | 9,033 | 496 | 496 | 9,033 | 0 | 497 | 9,033 | 0 | 496 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Left shift 4096 B | no-boundary / 1,048,576 B / 2.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Random 1024 | auto / 1,048,576 B / 2.000 | 47,122 | 6,478 | 212 | 1,315 | 6,266 | 6,479 | 7,581 | 6,266 | 0 |
| Random 1024 | fixed / 1,048,576 B / 2.000 | 555,488,641 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 1024 | no-chain / 1,048,576 B / 2.000 | 555,488,641 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 1024 | logical-limit / 1,048,576 B / 2.000 | 555,488,641 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Right shift 4096 B | no-boundary / 1,048,576 B / 2.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Three blocks | auto / 1,048,576 B / 2.000 | 149 | 16 | 3 | 4 | 13 | 17 | 17 | 13 | 0 |
| Three blocks | fixed / 1,048,576 B / 2.000 | 149 | 16 | 3 | 4 | 13 | 17 | 17 | 13 | 0 |
| Three blocks | no-chain / 1,048,576 B / 2.000 | 149 | 148 | 148 | 149 | 0 | 146 | 149 | 0 | 0 |
| Three blocks | no-block / 1,048,576 B / 2.000 | 31,018,918 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Three blocks | no-boundary / 1,048,576 B / 2.000 | 149 | 16 | 3 | 4 | 13 | 17 | 17 | 13 | 0 |
| Three blocks | logical-limit / 1,048,576 B / 2.000 | 149 | 16 | 3 | 4 | 13 | 17 | 17 | 13 | 0 |

</details>

<details>
<summary>RTX 5060 Ti schedule counters</summary>

| Layout | Profile / grant / WA limit | Program calls | Blocked repeats | DAG workers | Metadata B |
| --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | 2,917 | 0 | 0 | 0 |
| Aligned 256 seed 20261226 | fixed / 1,048,576 B / 2.000 | 3,025 | 0 | 0 | 0 |
| Aligned 256 seed 20261226 | no-chain / 1,048,576 B / 2.000 | 2,917 | 0 | 0 | 0 |
| Aligned 256 seed 20261226 | no-block / 1,048,576 B / 2.000 | 2,917 | 0 | 0 | 0 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 29 | 8 | 0 | 0 |
| Coprime rotation | no-block / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 664 |
| Coprime rotation | no-boundary / 1,048,576 B / 2.000 | 29 | 8 | 0 | 0 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Gaps 64 | no-chain / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Gaps 64 | no-boundary / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Gaps 64 | logical-limit / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | no-boundary / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Random 1024 | auto / 1,048,576 B / 2.000 | 47,122 | 0 | 0 | 0 |
| Random 1024 | fixed / 1,048,576 B / 2.000 | 0 | 0 | 262,027 | 4,575,720 |
| Random 1024 | no-chain / 1,048,576 B / 2.000 | 0 | 0 | 262,027 | 4,575,720 |
| Random 1024 | logical-limit / 1,048,576 B / 2.000 | 0 | 0 | 262,027 | 4,575,720 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Right shift 4096 B | no-boundary / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Three blocks | auto / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |
| Three blocks | fixed / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |
| Three blocks | no-chain / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |
| Three blocks | no-block / 1,048,576 B / 2.000 | 0 | 0 | 260,664 | 840 |
| Three blocks | no-boundary / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |
| Three blocks | logical-limit / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |

</details>

<details>
<summary>Arc A770 timings (ms)</summary>

| Layout | Profile / grant / WA limit | Route | Trials | Plan med. | Schedule med. | Record med. | GPU first | GPU med. | GPU min–max | Total first | Total med. | Total min–max |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | reuse | 3 | 0.083 | 0.663 | 0.388 | 4.433 | 4.432 | 3.945–4.438 | 5.937 | 5.890 | 5.401–5.896 |
| Aligned 256 seed 20261226 | fixed / 1,048,576 B / 2.000 | reuse | 3 | 0.082 | 0.629 | 0.327 | 4.915 | 4.291 | 3.829–4.683 | 7.991 | 5.657 | 5.178–6.065 |
| Aligned 256 seed 20261226 | no-chain / 1,048,576 B / 2.000 | reuse | 3 | 0.082 | 0.639 | 3.825 | 20.538 | 18.083 | 15.986–19.871 | 27.327 | 22.962 | 20.817–24.982 |
| Aligned 256 seed 20261226 | no-block / 1,048,576 B / 2.000 | reuse | 3 | 0.081 | 0.660 | 0.388 | 5.088 | 4.438 | 4.431–4.851 | 7.000 | 5.896 | 5.863–6.318 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.005 | 0.011 | 0.034 | 0.452 | 0.449 | 0.447–0.450 | 0.920 | 0.903 | 0.872–0.904 |
| Coprime rotation | no-block / 1,048,576 B / 2.000 | dag | 3 | 0.005 | 0.008 | 0.048 | 4.544 | 4.520 | 4.511–4.525 | 6.478 | 5.012 | 5.004–5.015 |
| Coprime rotation | no-boundary / 1,048,576 B / 2.000 | snapshot | 3 | 0.005 | 0.013 | 0.040 | 0.451 | 0.450 | 0.449–0.451 | 1.019 | 0.910 | 0.898–0.911 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | waves | 3 | 0.234 | 6.524 | 13.858 | 40.918 | 43.724 | 43.634–44.709 | 69.152 | 69.619 | 69.294–70.567 |
| Gaps 64 | no-chain / 1,048,576 B / 2.000 | waves | 3 | 0.183 | 6.490 | 13.863 | 41.645 | 44.044 | 42.583–44.154 | 67.158 | 69.729 | 68.606–70.369 |
| Gaps 64 | no-boundary / 1,048,576 B / 2.000 | waves | 3 | 0.170 | 6.493 | 13.836 | 37.307 | 44.106 | 43.642–44.213 | 62.468 | 69.903 | 69.316–70.353 |
| Gaps 64 | logical-limit / 1,048,576 B / 2.000 | waves | 3 | 0.173 | 6.509 | 13.840 | 41.805 | 44.042 | 42.920–44.489 | 67.856 | 70.080 | 68.247–70.155 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.007 | 0.004 | 0.039 | 1.656 | 1.650 | 1.649–1.658 | 2.277 | 2.048 | 2.048–2.126 |
| Left shift 4096 B | no-boundary / 1,048,576 B / 2.000 | waves | 3 | 0.008 | 0.004 | 0.047 | 15.728 | 15.699 | 15.663–15.706 | 16.129 | 16.181 | 16.150–16.190 |
| Random 1024 | auto / 1,048,576 B / 2.000 | reuse | 3 | 2.952 | 16.905 | 3.498 | 73.994 | 74.335 | 74.286–74.397 | 97.832 | 98.271 | 98.240–98.315 |
| Random 1024 | fixed / 1,048,576 B / 2.000 | dag | 3 | 2.960 | 13.160 | 2.621 | 1,183.074 | 1,190.562 | 1,187.898–1,190.784 | 1,210.747 | 1,209.833 | 1,207.005–1,210.446 |
| Random 1024 | no-chain / 1,048,576 B / 2.000 | dag | 3 | 0.962 | 17.230 | 4.093 | 1,186.350 | 1,186.623 | 1,184.468–1,186.831 | 1,210.436 | 1,209.907 | 1,207.472–1,212.946 |
| Random 1024 | logical-limit / 1,048,576 B / 2.000 | dag | 3 | 2.965 | 18.745 | 4.120 | 1,186.415 | 1,186.379 | 1,183.350–1,192.432 | 1,207.480 | 1,212.026 | 1,209.600–1,219.012 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | waves | 3 | 0.008 | 0.004 | 0.035 | 1.033 | 1.246 | 1.228–1.651 | 1.632 | 1.667 | 1.649–2.133 |
| Right shift 4096 B | no-boundary / 1,048,576 B / 2.000 | waves | 3 | 0.008 | 0.004 | 0.031 | 11.093 | 13.798 | 11.100–15.688 | 11.539 | 14.174 | 11.460–16.160 |
| Three blocks | auto / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.026 | 0.063 | 2.226 | 2.234 | 2.234–2.241 | 2.679 | 2.687 | 2.686–2.690 |
| Three blocks | fixed / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.025 | 0.063 | 2.344 | 2.234 | 2.214–2.257 | 2.822 | 2.685 | 2.674–2.708 |
| Three blocks | no-chain / 1,048,576 B / 2.000 | snapshot | 3 | 0.008 | 0.024 | 0.448 | 3.796 | 3.788 | 3.787–3.805 | 5.619 | 4.646 | 4.624–4.651 |
| Three blocks | no-block / 1,048,576 B / 2.000 | dag | 3 | 0.009 | 0.016 | 0.092 | 41.220 | 42.693 | 42.494–43.184 | 43.333 | 43.556 | 43.123–43.783 |
| Three blocks | no-boundary / 1,048,576 B / 2.000 | snapshot | 3 | 0.009 | 0.025 | 0.065 | 2.241 | 2.234 | 2.222–2.234 | 2.693 | 2.686 | 2.677–2.690 |
| Three blocks | logical-limit / 1,048,576 B / 2.000 | snapshot | 3 | 0.008 | 0.026 | 0.063 | 2.225 | 2.234 | 2.068–2.252 | 2.825 | 2.695 | 2.694–2.780 |

</details>

<details>
<summary>Arc A770 host timing ranges (ms)</summary>

| Layout | Profile / grant / WA limit | Plan first | Plan min–max | Schedule first | Schedule min–max | Record first | Record min–max |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | 0.092 | 0.083–0.095 | 0.672 | 0.660–0.664 | 0.414 | 0.387–0.389 |
| Aligned 256 seed 20261226 | fixed / 1,048,576 B / 2.000 | 0.244 | 0.082–0.089 | 1.059 | 0.628–0.630 | 0.712 | 0.327–0.331 |
| Aligned 256 seed 20261226 | no-chain / 1,048,576 B / 2.000 | 0.100 | 0.080–0.084 | 0.662 | 0.639–0.652 | 3.768 | 3.778–4.034 |
| Aligned 256 seed 20261226 | no-block / 1,048,576 B / 2.000 | 0.094 | 0.080–0.089 | 0.766 | 0.647–0.661 | 0.422 | 0.384–0.389 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 0.008 | 0.004–0.005 | 0.017 | 0.011–0.012 | 0.054 | 0.032–0.034 |
| Coprime rotation | no-block / 1,048,576 B / 2.000 | 0.017 | 0.004–0.006 | 0.012 | 0.008–0.008 | 1.081 | 0.047–0.052 |
| Coprime rotation | no-boundary / 1,048,576 B / 2.000 | 0.008 | 0.005–0.006 | 0.015 | 0.011–0.014 | 0.153 | 0.035–0.041 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 0.864 | 0.185–0.302 | 6.409 | 6.523–6.542 | 14.619 | 13.821–13.954 |
| Gaps 64 | no-chain / 1,048,576 B / 2.000 | 0.164 | 0.147–0.210 | 6.553 | 6.411–6.537 | 13.862 | 13.813–13.988 |
| Gaps 64 | no-boundary / 1,048,576 B / 2.000 | 0.171 | 0.168–0.191 | 6.414 | 6.453–6.519 | 13.808 | 13.830–14.212 |
| Gaps 64 | logical-limit / 1,048,576 B / 2.000 | 0.168 | 0.166–0.183 | 6.371 | 6.469–6.620 | 14.298 | 13.825–13.860 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 0.017 | 0.007–0.008 | 0.004 | 0.004–0.004 | 0.257 | 0.037–0.044 |
| Left shift 4096 B | no-boundary / 1,048,576 B / 2.000 | 0.007 | 0.007–0.008 | 0.003 | 0.004–0.004 | 0.040 | 0.042–0.049 |
| Random 1024 | auto / 1,048,576 B / 2.000 | 2.979 | 2.925–2.957 | 14.140 | 16.787–17.017 | 3.732 | 3.480–3.512 |
| Random 1024 | fixed / 1,048,576 B / 2.000 | 3.828 | 2.950–2.972 | 16.620 | 13.132–13.310 | 6.144 | 2.468–2.738 |
| Random 1024 | no-chain / 1,048,576 B / 2.000 | 0.970 | 0.952–2.950 | 18.158 | 17.230–18.511 | 4.215 | 4.069–4.221 |
| Random 1024 | logical-limit / 1,048,576 B / 2.000 | 1.427 | 2.958–3.018 | 16.439 | 18.203–18.848 | 2.540 | 4.102–4.127 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 0.011 | 0.007–0.008 | 0.005 | 0.004–0.004 | 0.289 | 0.033–0.037 |
| Right shift 4096 B | no-boundary / 1,048,576 B / 2.000 | 0.007 | 0.007–0.008 | 0.003 | 0.004–0.004 | 0.048 | 0.031–0.032 |
| Three blocks | auto / 1,048,576 B / 2.000 | 0.009 | 0.008–0.010 | 0.026 | 0.025–0.026 | 0.062 | 0.063–0.064 |
| Three blocks | fixed / 1,048,576 B / 2.000 | 0.009 | 0.008–0.009 | 0.024 | 0.024–0.025 | 0.065 | 0.063–0.063 |
| Three blocks | no-chain / 1,048,576 B / 2.000 | 0.008 | 0.008–0.008 | 0.024 | 0.024–0.024 | 0.494 | 0.447–0.448 |
| Three blocks | no-block / 1,048,576 B / 2.000 | 0.021 | 0.009–0.009 | 0.016 | 0.015–0.016 | 1.222 | 0.090–0.093 |
| Three blocks | no-boundary / 1,048,576 B / 2.000 | 0.008 | 0.009–0.009 | 0.025 | 0.025–0.025 | 0.063 | 0.061–0.068 |
| Three blocks | logical-limit / 1,048,576 B / 2.000 | 0.008 | 0.008–0.009 | 0.025 | 0.025–0.027 | 0.178 | 0.062–0.064 |

</details>

<details>
<summary>Arc A770 traffic and scratch</summary>

| Layout | Profile / grant / WA limit | Route | Reason / fallback | Moved B | Managed B | Scratch writes B | Peak scratch B | Managed WA | Total WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | reuse | reuse | 22,925,312 | 29,597,696 | 7,761,920 | 1,048,576 | 1.291049 | 1.629623 |
| Aligned 256 seed 20261226 | fixed / 1,048,576 B / 2.000 | reuse | reuse | 22,925,312 | 26,189,824 | 4,354,048 | 1,048,576 | 1.142398 | 1.332321 |
| Aligned 256 seed 20261226 | no-chain / 1,048,576 B / 2.000 | reuse | reuse | 22,925,312 | 29,597,696 | 7,761,920 | 1,048,576 | 1.291049 | 1.629623 |
| Aligned 256 seed 20261226 | no-block / 1,048,576 B / 2.000 | reuse | reuse | 22,925,312 | 29,597,696 | 7,761,920 | 1,048,576 | 1.291049 | 1.629623 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 16,777,212 | 16,777,212 | 8,388,608 | 1,048,576 | 1.000000 | 1.500000 |
| Coprime rotation | no-block / 1,048,576 B / 2.000 | dag | program_transfer_limit | 16,777,212 | 16,777,212 | 1,048,576 | 1,048,576 | 1.000000 | 1.062500 |
| Coprime rotation | no-boundary / 1,048,576 B / 2.000 | snapshot | snapshot | 16,777,212 | 16,777,212 | 8,388,608 | 1,048,576 | 1.000000 | 1.500000 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | no-chain / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | no-boundary / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Gaps 64 | logical-limit / 1,048,576 B / 2.000 | waves | bounded_open_paths | 146,407,780 | 146,407,780 | 0 | 0 | 1.000000 | 1.000000 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Left shift 4096 B | no-boundary / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Random 1024 | auto / 1,048,576 B / 2.000 | reuse | reuse | 2,220,906,456 | 2,732,926,944 | 512,937,128 | 917,504 | 1.230546 | 1.461504 |
| Random 1024 | fixed / 1,048,576 B / 2.000 | dag | program_transfer_limit | 2,220,906,456 | 2,220,906,456 | 1,048,108 | 1,048,108 | 1.000000 | 1.000472 |
| Random 1024 | no-chain / 1,048,576 B / 2.000 | dag | program_command_limit | 2,220,906,456 | 2,220,906,456 | 1,048,108 | 1,048,108 | 1.000000 | 1.000472 |
| Random 1024 | logical-limit / 1,048,576 B / 2.000 | dag | program_logical_command_limit | 2,220,906,456 | 2,220,906,456 | 1,048,108 | 1,048,108 | 1.000000 | 1.000472 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 1,048,576 | 1,048,576 | 1.000000 | 1.015625 |
| Right shift 4096 B | no-boundary / 1,048,576 B / 2.000 | waves | bounded_open_moves | 67,108,864 | 67,108,864 | 0 | 0 | 1.000000 | 1.000000 |
| Three blocks | auto / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |
| Three blocks | fixed / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |
| Three blocks | no-chain / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |
| Three blocks | no-block / 1,048,576 B / 2.000 | dag | program_transfer_limit | 123,033,016 | 123,033,016 | 1,042,656 | 1,042,656 | 1.000000 | 1.008475 |
| Three blocks | no-boundary / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |
| Three blocks | logical-limit / 1,048,576 B / 2.000 | snapshot | snapshot | 123,033,016 | 123,033,016 | 11,184,816 | 1,048,576 | 1.000000 | 1.090909 |

</details>

<details>
<summary>Arc A770 movement commands</summary>

| Layout | Profile / grant / WA limit | Logical transfers | Move cmds | Copy cmds | Copy regions | Dispatches | Barriers | Command bound | Chains | Waves |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | 2,917 | 656 | 190 | 190 | 466 | 507 | 656 | 464 | 0 |
| Aligned 256 seed 20261226 | fixed / 1,048,576 B / 2.000 | 3,025 | 531 | 157 | 157 | 374 | 397 | 531 | 372 | 0 |
| Aligned 256 seed 20261226 | no-chain / 1,048,576 B / 2.000 | 2,917 | 2,918 | 2,916 | 2,978 | 2 | 2,652 | 2,918 | 0 | 0 |
| Aligned 256 seed 20261226 | no-block / 1,048,576 B / 2.000 | 2,917 | 656 | 190 | 190 | 466 | 507 | 656 | 464 | 0 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 29 | 13 | 5 | 7 | 8 | 12 | 13 | 8 | 0 |
| Coprime rotation | no-block / 1,048,576 B / 2.000 | 4,456,447 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Coprime rotation | no-boundary / 1,048,576 B / 2.000 | 29 | 13 | 5 | 7 | 8 | 12 | 13 | 8 | 0 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 9,033 | 9,033 | 9,033 | 9,092 | 0 | 505 | 9,033 | 0 | 496 |
| Gaps 64 | no-chain / 1,048,576 B / 2.000 | 9,033 | 9,033 | 9,033 | 9,092 | 0 | 505 | 9,033 | 0 | 496 |
| Gaps 64 | no-boundary / 1,048,576 B / 2.000 | 9,033 | 9,033 | 9,033 | 9,092 | 0 | 505 | 9,033 | 0 | 496 |
| Gaps 64 | logical-limit / 1,048,576 B / 2.000 | 9,033 | 9,033 | 9,033 | 9,092 | 0 | 505 | 9,033 | 0 | 496 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Left shift 4096 B | no-boundary / 1,048,576 B / 2.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Random 1024 | auto / 1,048,576 B / 2.000 | 47,122 | 7,581 | 1,315 | 1,342 | 6,266 | 6,479 | 7,581 | 6,266 | 0 |
| Random 1024 | fixed / 1,048,576 B / 2.000 | 555,488,641 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 1024 | no-chain / 1,048,576 B / 2.000 | 555,488,641 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Random 1024 | logical-limit / 1,048,576 B / 2.000 | 555,488,641 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 1 | 2 | 0 | 0 | 2 | 4 | 2 | 0 | 1 |
| Right shift 4096 B | no-boundary / 1,048,576 B / 2.000 | 1 | 1 | 0 | 0 | 1 | 2 | 1 | 0 | 1 |
| Three blocks | auto / 1,048,576 B / 2.000 | 149 | 17 | 4 | 7 | 13 | 17 | 17 | 13 | 0 |
| Three blocks | fixed / 1,048,576 B / 2.000 | 149 | 17 | 4 | 7 | 13 | 17 | 17 | 13 | 0 |
| Three blocks | no-chain / 1,048,576 B / 2.000 | 149 | 149 | 149 | 281 | 0 | 146 | 149 | 0 | 0 |
| Three blocks | no-block / 1,048,576 B / 2.000 | 31,018,918 | 2 | 0 | 0 | 2 | 3 | 2 | 0 | 0 |
| Three blocks | no-boundary / 1,048,576 B / 2.000 | 149 | 17 | 4 | 7 | 13 | 17 | 17 | 13 | 0 |
| Three blocks | logical-limit / 1,048,576 B / 2.000 | 149 | 17 | 4 | 7 | 13 | 17 | 17 | 13 | 0 |

</details>

<details>
<summary>Arc A770 schedule counters</summary>

| Layout | Profile / grant / WA limit | Program calls | Blocked repeats | DAG workers | Metadata B |
| --- | --- | --- | --- | --- | --- |
| Aligned 256 seed 20261226 | auto / 1,048,576 B / 2.000 | 2,917 | 0 | 0 | 0 |
| Aligned 256 seed 20261226 | fixed / 1,048,576 B / 2.000 | 3,025 | 0 | 0 | 0 |
| Aligned 256 seed 20261226 | no-chain / 1,048,576 B / 2.000 | 2,917 | 0 | 0 | 0 |
| Aligned 256 seed 20261226 | no-block / 1,048,576 B / 2.000 | 2,917 | 0 | 0 | 0 |
| Coprime rotation | auto / 1,048,576 B / 2.000 | 29 | 8 | 0 | 0 |
| Coprime rotation | no-block / 1,048,576 B / 2.000 | 0 | 0 | 262,144 | 664 |
| Coprime rotation | no-boundary / 1,048,576 B / 2.000 | 29 | 8 | 0 | 0 |
| Gaps 64 | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Gaps 64 | no-chain / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Gaps 64 | no-boundary / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Gaps 64 | logical-limit / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Left shift 4096 B | no-boundary / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Random 1024 | auto / 1,048,576 B / 2.000 | 47,122 | 0 | 0 | 0 |
| Random 1024 | fixed / 1,048,576 B / 2.000 | 0 | 0 | 262,027 | 4,575,720 |
| Random 1024 | no-chain / 1,048,576 B / 2.000 | 0 | 0 | 262,027 | 4,575,720 |
| Random 1024 | logical-limit / 1,048,576 B / 2.000 | 0 | 0 | 262,027 | 4,575,720 |
| Right shift 4096 B | auto / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Right shift 4096 B | no-boundary / 1,048,576 B / 2.000 | 0 | 0 | 0 | 0 |
| Three blocks | auto / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |
| Three blocks | fixed / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |
| Three blocks | no-chain / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |
| Three blocks | no-block / 1,048,576 B / 2.000 | 0 | 0 | 260,664 | 840 |
| Three blocks | no-boundary / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |
| Three blocks | logical-limit / 1,048,576 B / 2.000 | 149 | 10 | 0 | 0 |

</details>

<!-- measurements:end -->

## Observations

Equal swap selects direct cycles at unit WA and zero scratch on both devices. Auto finishes in 1.142 ms on the RTX and 1.546 ms on the Arc. Full takes 1.629 ms and 4.079 ms respectively. Full uses 128 MiB of scratch for this case. The separate Rotate kernel is also measured, as are the scratch-backed Snapshot and Reuse requests.

Fibonacci swap selects Reuse and uses about 1 MiB of peak scratch at 1.634295 total WA. Auto takes 1.107 ms on the RTX and 2.945 ms on the Arc, compared with 49.007 ms and 54.447 ms for direct DAG. The additional writes buy wider parallel copies across the compressed dependency chain.

On Random 1024, Auto selects Reuse with Bands. The recorder uses seven movement commands on each GPU and 916,640 bytes of external scratch at WA 1.230958. The paired RTX run took 42.799 ms for Auto and 50.606 ms for Full. The Arc selection run took 69.216 ms for Auto and 104.416 ms for Standard.

Gaps 64 still takes 496 waves. Updating the source order incrementally reduced RTX scheduling time from 6.452 ms in the earlier cooperative run to 4.230 ms in the selection run. With that change common to both recorders, Bands reduced the RTX total from 12.637 to 9.985 ms and the Arc total from 65.381 to 17.118 ms. Full still wins on total time for this layout.

All three captures select reverse waves with Bands, zero external scratch and WA 1.000000. Capture-254 uses 74 dispatches on either GPU. On RTX the selection run for Capture-109 was effectively tied. Auto took 22.370 ms and Standard took 22.298 ms, with overlapping timing ranges. On Arc, Auto took 31.174 ms and Standard took 51.227 ms.

The ablations show where each optimization changes the route or work. On the RTX, Three blocks records 16 movement commands with chains and 148 without them, changing total time from 1.122 to 1.759 ms. Removing Repeat blocking exceeds the expansion limit and makes the same input fall back to the DAG at 24.376 ms. Applying the limit to logical calls makes Random 1024 fall back with 6,080.193 ms, compared with 55.326 ms for the 6,478-command Reuse run. Fixed checkpoints also trigger the expansion limit on Random 1024. The same fixed thresholds help Aligned 256 seed 20261226 on the RTX, giving 2.312 ms and WA 1.332321, compared with 2.587 ms and WA 1.629623 with grant-relative thresholds.

The two 4,096-byte shift directions record a tile-save dispatch followed by a tiled move. On the RTX, removing boundary staging cuts WA from 1.015625 to 1.000000 and slows the right shift from 0.610 to 4.086 ms and the left shift from 0.598 to 5.519 ms.


The 1.000 WA cap gives a closed cycle no writes for saving boundaries. For the large Near-equal swap, both the zero grant and the 4 KiB grant select a single cursor worker for 33,554,433 words. Some long serial dispatches ended with `VK_ERROR_DEVICE_LOST`. The scratch and WA controls list the affected profiles. Any completed observations for those profiles remain visible with their actual trial count. The smaller Near-equal swap verifies the same single-cycle geometry at both grants. The 4 KiB grant speeds up this input only when the WA cap allows scratch writes.


## Cooperative execution

The [cooperative recorder](vulkan/README.md#cooperative-execution) takes the same compressed plan and selected schedule as Auto. This earlier comparison uses the standard recorder in the Auto column. The current cooperative suite calls this baseline Standard. All three use a 1 MiB external grant and WA ceiling 2.000. The benchmark preallocates the grant outside the timer. Peak B shows the external payload space actually used. The address tables are counted separately as metadata. Their construction and allocation are included in recording time.

- **Bands** combines independent interval chains into a dispatch. Workgroups share address lists and each lane rotates its own offset using registers.
- **Uniform** uses the same batching and also tries to split a bounded final permutation into pieces of four words per lane. Each group stages internal heads in shared memory. External scratch holds only boundaries between groups for that permutation. A zero tail WG count means no uniform split was used.
- Both default to 128 lanes in the cooperative shader. The expanded tables also compare 32 and 64 lanes with interval descriptors and 64 and 128 lanes with one word per lane on four layouts. The separate `dag` and `coop-dag` rows force the direct and shared DAG traversals respectively. A dash in the summary marks an omitted duplicate configuration for layouts that have no ordered tail.

All times are milliseconds. The first three time columns are medians from planning through fence completion. The final three show GPU timestamps. A fresh process per layout rotates the profile order, with one first trial and three repeats per profile. The oracle checks every word after every trial. Logical WG and lane counts cover the cooperative movement shader only. Each logical group handles one work tile. Hardware dispatches are capped at 65,535 groups and stride over excess tiles. Fill is the fraction of lane assignments that do useful work, independent of the number of resident groups or elapsed cycles.

On Random 1024 the cooperative recorder packs 4,856 rotations into five dispatches. Two more dispatches finish the remaining transfers, bringing the movement count from 6,478 on the RTX and 7,581 on the Arc to seven on either GPU. The 128-lane Bands run reduces total time from 57.487 to 41.515 ms on the RTX and from 97.209 to 67.896 ms on the Arc. These are new interleaved measurements. The earlier main suite used a different profile mix.

The 128-lane Uniform run splits the final permutation across 1,026 workgroups and uses 4,096 external bytes at WA 1.230548. Bands retains 916,640 external bytes at WA 1.230958. Uniform requires 4,717,512 metadata bytes versus 614,128 for Bands. On the RTX its recording time rises from 7.622 to 21.886 ms. The smaller scratch footprint is useful when storage matters, while Bands gives the lower end-to-end time here.

The benefit depends on layout and device. On the RTX, Bands takes 7.535 ms versus Auto's 13.354 ms on Aligned 1024, but 1.229 ms versus 1.103 ms on Fibonacci swap.

#### Reverse wave copies

The four layouts below were remeasured with Auto and Bands interleaved on each device. Other rows retain their earlier measurements. The previous Bands run used the general scalar chain shader. The new wave shader skips shared address staging and copies one `uvec4` per lane when both addresses are 16-byte aligned. It handles a short tail or unaligned addresses with scalar accesses. This comparison includes both changes. The command counts and write amplification stayed the same.

Each pair shows medians in milliseconds, with the previous Bands run first and the new run second. The tables below compare the new run with Auto.

| GPU | Layout | Bands GPU time | Bands total time |
| --- | --- | --- | --- |
| RTX 5060 Ti | Disjoint copy | 0.071 → 0.042 | 0.476 → 0.506 |
| RTX 5060 Ti | Capture-254 | 23.120 → 20.802 | 25.565 → 23.285 |
| RTX 5060 Ti | Capture-261 | 22.791 → 20.795 | 24.920 → 22.832 |
| RTX 5060 Ti | Capture-109 | 22.944 → 20.814 | 24.438 → 22.306 |
| Arc A770 | Disjoint copy | 0.277 → 0.124 | 0.658 → 0.552 |
| Arc A770 | Capture-254 | 76.891 → 47.478 | 79.614 → 49.876 |
| Arc A770 | Capture-261 | 76.480 → 36.917 | 78.701 → 39.177 |
| Arc A770 | Capture-109 | 74.465 → 30.137 | 76.135 → 31.597 |

<!-- cooperative:start -->

### NVIDIA GeForce RTX 5060 Ti — cooperative execution

| Layout | Route | Auto | Bands | Uniform | GPU auto | GPU bands | GPU uniform |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Equal swap | dag | 1.143 | 1.136 | — | 0.695 | 0.682 | — |
| Skew swap | snapshot | 0.561 | 0.718 | 0.708 | 0.261 | 0.259 | 0.261 |
| Near-equal swap | snapshot | 1.116 | 1.367 | 1.373 | 0.721 | 0.830 | 0.828 |
| Fibonacci swap | reuse | 1.103 | 1.229 | 19.130 | 0.694 | 0.678 | 1.326 |
| Three blocks | snapshot | 1.123 | 1.303 | 1.282 | 0.738 | 0.743 | 0.742 |
| Random 16 | reuse | 0.763 | 0.811 | 16.661 | 0.240 | 0.168 | 0.794 |
| Random 64 | reuse | 2.393 | 2.075 | 17.327 | 1.340 | 0.912 | 1.542 |
| Random 1024 | reuse | 57.487 | 41.515 | 56.394 | 31.779 | 16.853 | 17.469 |
| Coprime rotation | snapshot | 0.374 | 0.469 | 0.493 | 0.079 | 0.081 | 0.081 |
| Disjoint copy | waves | 0.358 | 0.506 | — | 0.064 | 0.042 | — |
| Single cycle | snapshot | 0.332 | 0.436 | 0.427 | 0.053 | 0.051 | 0.051 |
| Right shift 256 B | waves | 0.512 | 0.509 | — | 0.234 | 0.233 | — |
| Left shift 256 B | waves | 0.631 | 0.614 | — | 0.332 | 0.334 | — |
| Right shift 4096 B | waves | 0.614 | 0.607 | — | 0.325 | 0.323 | — |
| Left shift 4096 B | waves | 0.605 | 0.602 | — | 0.327 | 0.325 | — |
| Right shift 1048576 B | waves | 0.609 | 0.622 | — | 0.300 | 0.301 | — |
| Left shift 1048576 B | waves | 0.642 | 0.649 | — | 0.321 | 0.322 | — |
| Random 64 seed 20261226 | reuse | 0.886 | 0.736 | 15.481 | 0.242 | 0.058 | 0.683 |
| Aligned 256 seed 20261226 | reuse | 2.664 | 1.731 | 1.701 | 0.954 | 0.094 | 0.093 |
| Random 64 seed 20261227 | snapshot | 0.690 | 0.659 | 0.640 | 0.165 | 0.042 | 0.042 |
| Aligned 256 seed 20261227 | reuse | 2.589 | 1.688 | 15.719 | 0.891 | 0.085 | 0.574 |
| Random 64 seed 512 | reuse | 0.884 | 0.734 | 16.332 | 0.244 | 0.058 | 0.664 |
| Aligned 256 seed 512 | reuse | 2.628 | 1.816 | 15.702 | 0.923 | 0.094 | 0.542 |
| Capture-254 | waves | 32.841 | 23.285 | — | 30.376 | 20.802 | — |
| Capture-261 | waves | 23.796 | 22.832 | — | 21.734 | 20.795 | — |
| Capture-109 | waves | 22.274 | 22.306 | — | 20.880 | 20.814 | — |
| Gaps 64 | waves | 14.897 | 12.217 | 12.231 | 6.421 | 3.023 | 3.020 |
| Random 256 | reuse | 12.355 | 8.555 | 24.286 | 7.145 | 4.153 | 4.785 |
| Aligned 1024 | reuse | 13.354 | 7.535 | 20.559 | 5.819 | 0.687 | 1.224 |

<details>
<summary>All profiles and timings (ms)</summary>

| Layout | Profile | Plan | Schedule | Record | GPU | GPU min–max | First total | Total | Total min–max |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Equal swap | auto | 0.007 | 0.001 | 0.393 | 0.695 | 0.694–0.696 | 28.124 | 1.143 | 1.138–1.145 |
| Equal swap | coop-bands | 0.007 | 0.001 | 0.401 | 0.682 | 0.681–0.686 | 52.546 | 1.136 | 1.135–1.148 |
| Skew swap | auto | 0.008 | 0.012 | 0.243 | 0.261 | 0.261–0.263 | 0.601 | 0.561 | 0.556–0.584 |
| Skew swap | coop | 0.007 | 0.012 | 0.376 | 0.261 | 0.261–0.261 | 0.742 | 0.708 | 0.657–0.747 |
| Skew swap | coop-bands | 0.008 | 0.013 | 0.394 | 0.259 | 0.252–0.260 | 90.121 | 0.718 | 0.700–0.729 |
| Near-equal swap | auto | 0.007 | 0.026 | 0.311 | 0.721 | 0.721–0.722 | 9.655 | 1.116 | 1.112–1.179 |
| Near-equal swap | coop | 0.007 | 0.026 | 0.445 | 0.828 | 0.827–0.832 | 1.390 | 1.373 | 1.367–1.477 |
| Near-equal swap | coop-bands | 0.007 | 0.026 | 0.447 | 0.830 | 0.828–0.832 | 36.481 | 1.367 | 1.365–1.422 |
| Near-equal swap | coop-dag | 0.007 | 0.002 | 0.378 | 13.851 | 13.846–13.857 | 112.111 | 14.299 | 14.295–14.341 |
| Near-equal swap | dag | 0.008 | 0.002 | 0.384 | 26.710 | 26.696–26.741 | 138.046 | 27.156 | 27.139–27.185 |
| Fibonacci swap | auto | 0.012 | 0.030 | 0.317 | 0.694 | 0.693–0.698 | 9.037 | 1.103 | 1.095–1.104 |
| Fibonacci swap | coop | 0.012 | 0.030 | 17.688 | 1.326 | 1.323–1.330 | 60.834 | 19.130 | 18.684–19.334 |
| Fibonacci swap | coop-bands | 0.012 | 0.030 | 0.457 | 0.678 | 0.677–0.687 | 1.246 | 1.229 | 1.226–1.240 |
| Fibonacci swap | coop128x1 | 0.011 | 0.030 | 17.383 | 0.850 | 0.848–0.852 | 19.210 | 18.348 | 18.165–18.380 |
| Fibonacci swap | coop32x0 | 0.011 | 0.030 | 0.490 | 0.899 | 0.890–0.901 | 35.429 | 1.477 | 1.470–1.482 |
| Fibonacci swap | coop64x0 | 0.012 | 0.030 | 0.458 | 0.670 | 0.669–0.671 | 36.034 | 1.221 | 1.217–1.222 |
| Fibonacci swap | coop64x1 | 0.012 | 0.029 | 18.096 | 0.888 | 0.879–0.891 | 17.653 | 19.111 | 18.752–20.497 |
| Three blocks | auto | 0.010 | 0.032 | 0.298 | 0.738 | 0.736–0.739 | 18.323 | 1.123 | 1.115–1.126 |
| Three blocks | coop | 0.009 | 0.032 | 0.444 | 0.742 | 0.739–0.742 | 1.266 | 1.282 | 1.259–1.294 |
| Three blocks | coop-bands | 0.009 | 0.031 | 0.449 | 0.743 | 0.741–0.761 | 36.406 | 1.303 | 1.281–1.305 |
| Random 16 | auto | 0.030 | 0.090 | 0.352 | 0.240 | 0.238–0.241 | 9.395 | 0.763 | 0.742–0.772 |
| Random 16 | coop | 0.026 | 0.082 | 15.651 | 0.794 | 0.789–0.805 | 15.635 | 16.661 | 15.681–16.928 |
| Random 16 | coop-bands | 0.025 | 0.081 | 0.480 | 0.168 | 0.168–0.169 | 0.817 | 0.811 | 0.783–0.817 |
| Random 16 | coop128x1 | 0.031 | 0.083 | 15.598 | 0.331 | 0.329–0.333 | 48.025 | 16.124 | 15.508–17.187 |
| Random 16 | coop32x0 | 0.030 | 0.083 | 0.448 | 0.218 | 0.210–0.220 | 36.068 | 0.829 | 0.780–1.033 |
| Random 16 | coop64x0 | 0.023 | 0.083 | 0.434 | 0.169 | 0.165–0.169 | 45.275 | 0.767 | 0.760–1.178 |
| Random 16 | coop64x1 | 0.030 | 0.084 | 15.128 | 0.374 | 0.372–0.383 | 13.276 | 15.702 | 15.395–16.401 |
| Random 64 | auto | 0.062 | 0.358 | 0.571 | 1.340 | 1.340–1.340 | 10.777 | 2.393 | 2.385–2.414 |
| Random 64 | coop | 0.064 | 0.357 | 15.271 | 1.542 | 1.540–1.554 | 16.896 | 17.327 | 15.915–17.361 |
| Random 64 | coop-bands | 0.062 | 0.359 | 0.671 | 0.912 | 0.911–0.916 | 46.360 | 2.075 | 2.056–2.078 |
| Random 1024 | auto | 0.952 | 16.070 | 8.498 | 31.779 | 31.745–31.782 | 73.873 | 57.487 | 57.405–57.781 |
| Random 1024 | coop | 0.953 | 15.958 | 21.886 | 17.469 | 17.460–17.476 | 56.154 | 56.394 | 56.263–56.415 |
| Random 1024 | coop-bands | 0.946 | 16.023 | 7.622 | 16.853 | 16.836–16.853 | 41.420 | 41.515 | 41.457–41.541 |
| Random 1024 | coop128x1 | 0.972 | 16.364 | 22.111 | 16.973 | 16.972–16.983 | 89.965 | 56.324 | 56.247–57.369 |
| Random 1024 | coop32x0 | 0.940 | 16.169 | 7.634 | 22.014 | 22.013–22.016 | 95.265 | 46.846 | 46.770–46.935 |
| Random 1024 | coop64x0 | 0.957 | 16.100 | 7.629 | 17.388 | 17.382–17.389 | 78.158 | 42.166 | 42.035–42.257 |
| Random 1024 | coop64x1 | 0.957 | 16.150 | 22.268 | 17.570 | 17.567–17.572 | 56.655 | 57.042 | 56.813–57.163 |
| Coprime rotation | auto | 0.003 | 0.013 | 0.234 | 0.079 | 0.078–0.080 | 8.353 | 0.374 | 0.364–0.386 |
| Coprime rotation | coop | 0.003 | 0.014 | 0.351 | 0.081 | 0.080–0.081 | 44.044 | 0.493 | 0.452–0.507 |
| Coprime rotation | coop-bands | 0.004 | 0.017 | 0.321 | 0.081 | 0.080–0.081 | 0.530 | 0.469 | 0.465–0.481 |
| Coprime rotation | coop-dag | 0.003 | 0.001 | 0.326 | 8.033 | 8.026–8.039 | 105.729 | 8.402 | 8.397–8.414 |
| Coprime rotation | dag | 0.003 | 0.002 | 0.326 | 1.637 | 1.631–1.643 | 104.458 | 2.036 | 2.001–2.052 |
| Disjoint copy | auto | 0.009 | 0.005 | 0.231 | 0.064 | 0.064–0.066 | 0.344 | 0.358 | 0.353–0.364 |
| Disjoint copy | coop-bands | 0.007 | 0.004 | 0.408 | 0.042 | 0.042–0.042 | 27.505 | 0.506 | 0.464–0.525 |
| Single cycle | auto | 0.005 | 0.009 | 0.222 | 0.053 | 0.052–0.053 | 0.380 | 0.332 | 0.324–0.643 |
| Single cycle | coop | 0.004 | 0.008 | 0.319 | 0.051 | 0.043–0.052 | 89.582 | 0.427 | 0.413–0.447 |
| Single cycle | coop-bands | 0.004 | 0.009 | 0.330 | 0.051 | 0.042–0.052 | 0.528 | 0.436 | 0.426–0.455 |
| Right shift 256 B | auto | 0.007 | 0.003 | 0.228 | 0.234 | 0.233–0.235 | 0.507 | 0.512 | 0.508–0.521 |
| Right shift 256 B | coop-bands | 0.006 | 0.004 | 0.228 | 0.233 | 0.233–0.235 | 39.789 | 0.509 | 0.502–0.558 |
| Left shift 256 B | auto | 0.007 | 0.004 | 0.253 | 0.332 | 0.332–0.332 | 40.458 | 0.631 | 0.606–0.796 |
| Left shift 256 B | coop-bands | 0.007 | 0.004 | 0.229 | 0.334 | 0.333–0.335 | 0.613 | 0.614 | 0.611–0.615 |
| Right shift 4096 B | auto | 0.007 | 0.004 | 0.239 | 0.325 | 0.321–0.326 | 38.249 | 0.614 | 0.596–0.625 |
| Right shift 4096 B | coop-bands | 0.007 | 0.004 | 0.232 | 0.323 | 0.323–0.327 | 0.599 | 0.607 | 0.595–0.614 |
| Left shift 4096 B | auto | 0.007 | 0.004 | 0.226 | 0.327 | 0.326–0.330 | 38.258 | 0.605 | 0.601–0.606 |
| Left shift 4096 B | coop-bands | 0.008 | 0.004 | 0.227 | 0.325 | 0.325–0.325 | 0.613 | 0.602 | 0.601–0.638 |
| Right shift 1048576 B | auto | 0.006 | 0.003 | 0.260 | 0.300 | 0.299–0.301 | 38.970 | 0.609 | 0.609–0.621 |
| Right shift 1048576 B | coop-bands | 0.006 | 0.003 | 0.261 | 0.301 | 0.300–0.301 | 0.621 | 0.622 | 0.601–0.647 |
| Left shift 1048576 B | auto | 0.007 | 0.004 | 0.267 | 0.321 | 0.321–0.322 | 0.660 | 0.642 | 0.640–0.644 |
| Left shift 1048576 B | coop-bands | 0.007 | 0.004 | 0.269 | 0.322 | 0.322–0.323 | 39.830 | 0.649 | 0.642–0.653 |
| Random 64 seed 20261226 | auto | 0.054 | 0.154 | 0.372 | 0.242 | 0.242–0.248 | 18.060 | 0.886 | 0.846–0.888 |
| Random 64 seed 20261226 | coop | 0.042 | 0.148 | 14.548 | 0.683 | 0.679–0.686 | 14.935 | 15.481 | 14.857–15.550 |
| Random 64 seed 20261226 | coop-bands | 0.046 | 0.149 | 0.421 | 0.058 | 0.058–0.059 | 35.373 | 0.736 | 0.718–0.749 |
| Aligned 256 seed 20261226 | auto | 0.098 | 0.685 | 0.857 | 0.954 | 0.952–0.957 | 11.807 | 2.664 | 2.634–2.666 |
| Aligned 256 seed 20261226 | coop | 0.091 | 0.688 | 0.790 | 0.093 | 0.080–0.094 | 1.759 | 1.701 | 1.691–1.888 |
| Aligned 256 seed 20261226 | coop-bands | 0.097 | 0.705 | 0.780 | 0.094 | 0.082–0.096 | 91.019 | 1.731 | 1.699–1.773 |
| Random 64 seed 20261227 | auto | 0.039 | 0.126 | 0.301 | 0.165 | 0.164–0.165 | 17.413 | 0.690 | 0.683–0.690 |
| Random 64 seed 20261227 | coop | 0.038 | 0.125 | 0.379 | 0.042 | 0.040–0.042 | 0.714 | 0.640 | 0.636–0.658 |
| Random 64 seed 20261227 | coop-bands | 0.038 | 0.128 | 0.401 | 0.042 | 0.041–0.049 | 35.432 | 0.659 | 0.652–0.660 |
| Aligned 256 seed 20261227 | auto | 0.106 | 0.679 | 0.854 | 0.891 | 0.888–0.903 | 21.536 | 2.589 | 2.532–2.687 |
| Aligned 256 seed 20261227 | coop | 0.107 | 0.685 | 14.268 | 0.574 | 0.570–0.579 | 63.217 | 15.719 | 15.109–15.832 |
| Aligned 256 seed 20261227 | coop-bands | 0.106 | 0.678 | 0.761 | 0.085 | 0.085–0.086 | 1.737 | 1.688 | 1.680–1.691 |
| Random 64 seed 512 | auto | 0.059 | 0.152 | 0.380 | 0.244 | 0.244–0.245 | 17.988 | 0.884 | 0.849–0.892 |
| Random 64 seed 512 | coop | 0.045 | 0.140 | 15.409 | 0.664 | 0.660–0.669 | 15.302 | 16.332 | 14.303–16.346 |
| Random 64 seed 512 | coop-bands | 0.045 | 0.139 | 0.426 | 0.058 | 0.056–0.059 | 35.565 | 0.734 | 0.705–0.747 |
| Aligned 256 seed 512 | auto | 0.101 | 0.706 | 0.849 | 0.923 | 0.918–0.924 | 22.194 | 2.628 | 2.618–2.673 |
| Aligned 256 seed 512 | coop | 0.098 | 0.688 | 14.150 | 0.542 | 0.532–0.553 | 15.028 | 15.702 | 14.505–16.120 |
| Aligned 256 seed 512 | coop-bands | 0.101 | 0.700 | 0.848 | 0.094 | 0.082–0.096 | 51.207 | 1.816 | 1.760–1.819 |
| Capture-254 | auto | 0.330 | 0.863 | 1.209 | 30.376 | 30.335–30.394 | 34.013 | 32.841 | 32.814–32.991 |
| Capture-254 | coop-bands | 0.332 | 0.860 | 1.223 | 20.802 | 20.796–20.802 | 50.546 | 23.285 | 23.258–23.288 |
| Capture-261 | auto | 0.366 | 0.614 | 0.976 | 21.734 | 21.732–21.741 | 63.645 | 23.796 | 23.768–24.036 |
| Capture-261 | coop-bands | 0.348 | 0.606 | 1.027 | 20.795 | 20.740–20.796 | 42.401 | 22.832 | 22.785–23.117 |
| Capture-109 | auto | 0.174 | 0.373 | 0.786 | 20.880 | 20.874–20.901 | 22.702 | 22.274 | 22.268–22.304 |
| Capture-109 | coop-bands | 0.174 | 0.375 | 0.879 | 20.814 | 20.804–20.832 | 78.491 | 22.306 | 22.301–22.327 |
| Gaps 64 | auto | 0.148 | 6.452 | 1.827 | 6.421 | 6.412–6.513 | 16.879 | 14.897 | 14.880–15.299 |
| Gaps 64 | coop | 0.148 | 6.428 | 2.561 | 3.020 | 3.011–3.030 | 38.862 | 12.231 | 12.217–12.252 |
| Gaps 64 | coop-bands | 0.151 | 6.428 | 2.550 | 3.023 | 3.017–3.028 | 12.305 | 12.217 | 12.211–12.232 |
| Random 256 | auto | 0.227 | 2.672 | 2.115 | 7.145 | 7.144–7.162 | 29.076 | 12.355 | 11.689–12.484 |
| Random 256 | coop | 0.213 | 2.113 | 17.092 | 4.785 | 4.747–4.785 | 24.009 | 24.286 | 23.934–24.459 |
| Random 256 | coop-bands | 0.231 | 2.123 | 1.991 | 4.153 | 4.145–4.169 | 66.889 | 8.555 | 8.506–9.131 |
| Aligned 1024 | auto | 0.364 | 4.229 | 2.703 | 5.819 | 5.800–5.827 | 24.557 | 13.354 | 13.273–13.391 |
| Aligned 1024 | coop | 0.361 | 4.241 | 14.623 | 1.224 | 1.197–1.229 | 67.219 | 20.559 | 17.991–21.426 |
| Aligned 1024 | coop-bands | 0.360 | 4.239 | 2.196 | 0.687 | 0.687–0.691 | 7.603 | 7.535 | 7.521–7.591 |
| Aligned 1024 | coop128x1 | 0.355 | 2.859 | 13.449 | 0.855 | 0.844–0.862 | 17.316 | 17.589 | 17.389–19.654 |
| Aligned 1024 | coop32x0 | 0.360 | 2.876 | 2.343 | 0.695 | 0.693–0.697 | 125.095 | 6.443 | 6.383–6.594 |
| Aligned 1024 | coop64x0 | 0.369 | 2.899 | 2.190 | 0.692 | 0.681–0.695 | 6.303 | 6.229 | 6.188–6.268 |
| Aligned 1024 | coop64x1 | 0.369 | 2.896 | 13.604 | 0.885 | 0.883–0.890 | 64.965 | 17.839 | 17.771–18.052 |

</details>

<details>
<summary>Writes, scratch and command counts</summary>

| Layout | Profile | Managed B | Scratch writes B | Peak B | Metadata B | WA | Commands | Barriers |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Equal swap | auto | 134,217,728 | 0 | 0 | 328 | 1.000000000 | 1 | 2 |
| Equal swap | coop-bands | 134,217,728 | 0 | 0 | 56 | 1.000000000 | 1 | 2 |
| Skew swap | auto | 67,108,868 | 1,048,324 | 1,048,324 | 0 | 1.015621244 | 6 | 7 |
| Skew swap | coop | 67,108,868 | 1,048,324 | 1,048,324 | 240 | 1.015621244 | 5 | 7 |
| Skew swap | coop-bands | 67,108,868 | 1,048,324 | 1,048,324 | 240 | 1.015621244 | 5 | 7 |
| Near-equal swap | auto | 134,217,732 | 67,108,868 | 1,048,576 | 0 | 1.500000015 | 67 | 68 |
| Near-equal swap | coop | 134,217,732 | 67,108,868 | 1,048,576 | 4,336 | 1.500000015 | 67 | 68 |
| Near-equal swap | coop-bands | 134,217,732 | 67,108,868 | 1,048,576 | 4,336 | 1.500000015 | 67 | 68 |
| Near-equal swap | coop-dag | 134,217,732 | 1,040,448 | 1,040,448 | 664 | 1.007751941 | 2 | 3 |
| Near-equal swap | dag | 134,217,732 | 1,040,448 | 1,040,448 | 664 | 1.007751941 | 2 | 3 |
| Fibonacci swap | auto | 126,884,808 | 31,039,212 | 1,024,988 | 0 | 1.634295226 | 36 | 37 |
| Fibonacci swap | coop | 126,884,808 | 4,020 | 4,020 | 4,148,384 | 1.313123905 | 5 | 6 |
| Fibonacci swap | coop-bands | 126,884,808 | 785,672 | 785,672 | 2,608 | 1.321212923 | 5 | 6 |
| Fibonacci swap | coop128x1 | 126,884,808 | 16,072 | 16,072 | 4,244,800 | 1.313248627 | 5 | 6 |
| Fibonacci swap | coop32x0 | 126,884,808 | 785,672 | 785,672 | 2,608 | 1.321212923 | 5 | 6 |
| Fibonacci swap | coop64x0 | 126,884,808 | 785,672 | 785,672 | 2,608 | 1.321212923 | 5 | 6 |
| Fibonacci swap | coop64x1 | 126,884,808 | 32,140 | 32,140 | 4,373,344 | 1.313414908 | 5 | 6 |
| Three blocks | auto | 123,033,016 | 11,184,816 | 1,048,576 | 0 | 1.090909061 | 16 | 17 |
| Three blocks | coop | 123,033,016 | 11,184,816 | 1,048,576 | 1,872 | 1.090909061 | 14 | 15 |
| Three blocks | coop-bands | 123,033,016 | 11,184,816 | 1,048,576 | 1,872 | 1.090909061 | 14 | 15 |
| Random 16 | auto | 43,992,712 | 8,095,232 | 1,039,584 | 0 | 1.414129495 | 43 | 44 |
| Random 16 | coop | 43,992,712 | 3,976 | 3,976 | 4,097,912 | 1.194460933 | 4 | 5 |
| Random 16 | coop-bands | 43,992,712 | 936,448 | 936,448 | 4,352 | 1.219776506 | 4 | 5 |
| Random 16 | coop128x1 | 43,992,712 | 15,884 | 15,884 | 4,193,176 | 1.194784222 | 4 | 5 |
| Random 16 | coop32x0 | 43,992,712 | 936,448 | 936,448 | 4,352 | 1.219776506 | 4 | 5 |
| Random 16 | coop64x0 | 43,992,712 | 936,448 | 936,448 | 4,352 | 1.219776506 | 4 | 5 |
| Random 16 | coop64x1 | 43,992,712 | 31,756 | 31,756 | 4,320,152 | 1.195215129 | 4 | 5 |
| Random 64 | auto | 156,551,756 | 31,956,668 | 1,017,580 | 0 | 1.484692676 | 238 | 239 |
| Random 64 | coop | 156,551,756 | 1,375,664 | 1,013,192 | 4,197,952 | 1.243836635 | 9 | 10 |
| Random 64 | coop-bands | 156,551,756 | 2,385,244 | 1,013,728 | 22,976 | 1.251788089 | 9 | 10 |
| Random 1024 | auto | 2,732,926,944 | 512,937,128 | 917,504 | 0 | 1.461504181 | 6,478 | 6,479 |
| Random 1024 | coop | 2,732,926,944 | 4,096 | 4,096 | 4,717,512 | 1.230547569 | 7 | 8 |
| Random 1024 | coop-bands | 2,732,926,944 | 916,640 | 916,640 | 614,128 | 1.230958457 | 7 | 8 |
| Random 1024 | coop128x1 | 2,732,926,944 | 16,380 | 16,380 | 4,815,720 | 1.230553100 | 7 | 8 |
| Random 1024 | coop32x0 | 2,732,926,944 | 916,640 | 916,640 | 614,128 | 1.230958457 | 7 | 8 |
| Random 1024 | coop64x0 | 2,732,926,944 | 916,640 | 916,640 | 614,128 | 1.230958457 | 7 | 8 |
| Random 1024 | coop64x1 | 2,732,926,944 | 32,752 | 32,752 | 4,946,696 | 1.230560472 | 7 | 8 |
| Coprime rotation | auto | 16,777,212 | 8,388,608 | 1,048,576 | 0 | 1.500000119 | 11 | 12 |
| Coprime rotation | coop | 16,777,212 | 8,388,608 | 1,048,576 | 752 | 1.500000119 | 11 | 12 |
| Coprime rotation | coop-bands | 16,777,212 | 8,388,608 | 1,048,576 | 752 | 1.500000119 | 11 | 12 |
| Coprime rotation | coop-dag | 16,777,212 | 1,048,576 | 1,048,576 | 664 | 1.062500015 | 2 | 3 |
| Coprime rotation | dag | 16,777,212 | 1,048,576 | 1,048,576 | 664 | 1.062500015 | 2 | 3 |
| Disjoint copy | auto | 16,777,216 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Disjoint copy | coop-bands | 16,777,216 | 0 | 0 | 48 | 1.000000000 | 1 | 2 |
| Single cycle | auto | 16,777,216 | 1,048,324 | 1,048,324 | 0 | 1.062484980 | 6 | 7 |
| Single cycle | coop | 16,777,216 | 1,048,324 | 1,048,324 | 240 | 1.062484980 | 5 | 7 |
| Single cycle | coop-bands | 16,777,216 | 1,048,324 | 1,048,324 | 240 | 1.062484980 | 5 | 7 |
| Right shift 256 B | auto | 67,108,864 | 1,048,320 | 1,048,320 | 0 | 1.015621185 | 2 | 4 |
| Right shift 256 B | coop-bands | 67,108,864 | 1,048,320 | 1,048,320 | 0 | 1.015621185 | 2 | 4 |
| Left shift 256 B | auto | 67,108,864 | 1,048,320 | 1,048,320 | 0 | 1.015621185 | 2 | 4 |
| Left shift 256 B | coop-bands | 67,108,864 | 1,048,320 | 1,048,320 | 0 | 1.015621185 | 2 | 4 |
| Right shift 4096 B | auto | 67,108,864 | 1,048,576 | 1,048,576 | 0 | 1.015625000 | 2 | 4 |
| Right shift 4096 B | coop-bands | 67,108,864 | 1,048,576 | 1,048,576 | 0 | 1.015625000 | 2 | 4 |
| Left shift 4096 B | auto | 67,108,864 | 1,048,576 | 1,048,576 | 0 | 1.015625000 | 2 | 4 |
| Left shift 4096 B | coop-bands | 67,108,864 | 1,048,576 | 1,048,576 | 0 | 1.015625000 | 2 | 4 |
| Right shift 1048576 B | auto | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Right shift 1048576 B | coop-bands | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Left shift 1048576 B | auto | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Left shift 1048576 B | coop-bands | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Random 64 seed 20261226 | auto | 7,380,588 | 2,610,116 | 1,043,916 | 0 | 1.718272671 | 116 | 117 |
| Random 64 seed 20261226 | coop | 7,380,588 | 3,976 | 3,976 | 4,117,472 | 1.270050090 | 3 | 4 |
| Random 64 seed 20261226 | coop-bands | 7,380,588 | 1,043,916 | 1,043,916 | 11,608 | 1.448906403 | 3 | 4 |
| Aligned 256 seed 20261226 | auto | 29,597,696 | 7,761,920 | 1,048,576 | 0 | 1.629623012 | 505 | 507 |
| Aligned 256 seed 20261226 | coop | 29,597,696 | 1,048,576 | 1,048,576 | 45,816 | 1.336787565 | 7 | 9 |
| Aligned 256 seed 20261226 | coop-bands | 29,597,696 | 1,048,576 | 1,048,576 | 45,816 | 1.336787565 | 7 | 9 |
| Random 64 seed 20261227 | auto | 5,650,576 | 1,041,632 | 1,041,632 | 0 | 1.184340853 | 65 | 66 |
| Random 64 seed 20261227 | coop | 5,650,576 | 1,041,632 | 1,041,632 | 8,912 | 1.184340853 | 3 | 4 |
| Random 64 seed 20261227 | coop-bands | 5,650,576 | 1,041,632 | 1,041,632 | 8,912 | 1.184340853 | 3 | 4 |
| Aligned 256 seed 20261227 | auto | 29,573,120 | 8,331,264 | 1,040,384 | 0 | 1.701102941 | 501 | 502 |
| Aligned 256 seed 20261227 | coop | 29,573,120 | 0 | 0 | 4,314,280 | 1.327205882 | 3 | 4 |
| Aligned 256 seed 20261227 | coop-bands | 29,573,120 | 1,040,384 | 1,040,384 | 45,144 | 1.373897059 | 4 | 5 |
| Random 64 seed 512 | auto | 6,940,524 | 2,369,444 | 1,046,228 | 0 | 1.657371823 | 119 | 120 |
| Random 64 seed 512 | coop | 6,940,524 | 3,900 | 3,900 | 4,026,416 | 1.236254804 | 3 | 4 |
| Random 64 seed 512 | coop-bands | 6,940,524 | 1,046,228 | 1,046,228 | 11,928 | 1.421811302 | 3 | 4 |
| Aligned 256 seed 512 | auto | 28,733,440 | 6,909,952 | 1,040,384 | 0 | 1.556986939 | 484 | 485 |
| Aligned 256 seed 512 | coop | 28,733,440 | 12,288 | 12,288 | 4,291,992 | 1.255680802 | 6 | 7 |
| Aligned 256 seed 512 | coop-bands | 28,733,440 | 1,052,672 | 1,040,384 | 45,592 | 1.301127214 | 7 | 8 |
| Capture-254 | auto | 4,023,140,352 | 0 | 0 | 0 | 1.000000000 | 360 | 75 |
| Capture-254 | coop-bands | 4,023,140,352 | 0 | 0 | 150,336 | 1.000000000 | 74 | 75 |
| Capture-261 | auto | 4,027,624,448 | 0 | 0 | 0 | 1.000000000 | 189 | 60 |
| Capture-261 | coop-bands | 4,027,624,448 | 0 | 0 | 111,360 | 1.000000000 | 61 | 62 |
| Capture-109 | auto | 4,072,341,504 | 0 | 0 | 0 | 1.000000000 | 255 | 143 |
| Capture-109 | coop-bands | 4,072,341,504 | 0 | 0 | 86,448 | 1.000000000 | 144 | 145 |
| Gaps 64 | auto | 146,407,780 | 0 | 0 | 0 | 1.000000000 | 496 | 497 |
| Gaps 64 | coop | 146,407,780 | 0 | 0 | 433,584 | 1.000000000 | 496 | 497 |
| Gaps 64 | coop-bands | 146,407,780 | 0 | 0 | 433,584 | 1.000000000 | 496 | 497 |
| Random 256 | auto | 665,069,244 | 120,524,072 | 917,504 | 0 | 1.440233071 | 1,431 | 1,433 |
| Random 256 | coop | 665,069,244 | 9,856 | 4,496 | 4,334,616 | 1.219293616 | 33 | 34 |
| Random 256 | coop-bands | 665,069,244 | 923,200 | 917,456 | 138,536 | 1.220968055 | 35 | 36 |
| Aligned 1024 | auto | 126,603,264 | 31,469,568 | 1,028,096 | 0 | 1.643751597 | 1,999 | 2,002 |
| Aligned 1024 | coop | 126,603,264 | 16,384 | 1,028,096 | 4,541,696 | 1.316679445 | 17 | 19 |
| Aligned 1024 | coop-bands | 126,603,264 | 1,040,384 | 1,028,096 | 172,120 | 1.327327711 | 18 | 20 |
| Aligned 1024 | coop128x1 | 126,603,264 | 32,768 | 1,028,096 | 4,640,000 | 1.316849817 | 18 | 20 |
| Aligned 1024 | coop32x0 | 126,603,264 | 1,040,384 | 1,028,096 | 172,120 | 1.327327711 | 18 | 20 |
| Aligned 1024 | coop64x0 | 126,603,264 | 1,040,384 | 1,028,096 | 172,120 | 1.327327711 | 18 | 20 |
| Aligned 1024 | coop64x1 | 126,603,264 | 45,056 | 1,028,096 | 4,738,304 | 1.316977596 | 18 | 20 |

</details>

<details>
<summary>Cooperative shader work assignment</summary>

| Layout | Profile | Rotations | Batches | Tail WGs | Logical WGs | Active lanes | Fill |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Equal swap | coop-bands | 1 | 1 | 0 | 32,768 | 4,194,304 | 100.00% |
| Skew swap | coop | 0 | 0 | 0 | 2,523 | 322,563 | 99.88% |
| Skew swap | coop-bands | 0 | 0 | 0 | 2,523 | 322,563 | 99.88% |
| Near-equal swap | coop | 0 | 0 | 0 | 133,124 | 17,039,425 | 100.00% |
| Near-equal swap | coop-bands | 0 | 0 | 0 | 133,124 | 17,039,425 | 100.00% |
| Fibonacci swap | coop | 33 | 3 | 1,005 | 60,098 | 7,691,943 | 99.99% |
| Fibonacci swap | coop-bands | 33 | 3 | 0 | 62,165 | 7,956,221 | 99.99% |
| Fibonacci swap | coop128x1 | 33 | 3 | 4,018 | 63,111 | 8,077,614 | 99.99% |
| Fibonacci swap | coop32x0 | 33 | 3 | 0 | 248,645 | 7,956,221 | 99.99% |
| Fibonacci swap | coop64x0 | 33 | 3 | 0 | 124,326 | 7,956,221 | 99.99% |
| Fibonacci swap | coop64x1 | 33 | 3 | 8,035 | 126,221 | 8,077,614 | 99.99% |
| Three blocks | coop | 0 | 0 | 0 | 27,311 | 3,495,274 | 99.98% |
| Three blocks | coop-bands | 0 | 0 | 0 | 27,311 | 3,495,274 | 99.98% |
| Random 16 | coop | 29 | 2 | 994 | 14,990 | 1,916,682 | 99.89% |
| Random 16 | coop-bands | 29 | 2 | 0 | 17,666 | 2,257,920 | 99.85% |
| Random 16 | coop128x1 | 29 | 2 | 3,971 | 17,967 | 2,297,630 | 99.91% |
| Random 16 | coop32x0 | 29 | 2 | 0 | 70,585 | 2,257,920 | 99.96% |
| Random 16 | coop64x0 | 29 | 2 | 0 | 35,305 | 2,257,920 | 99.93% |
| Random 16 | coop64x1 | 29 | 2 | 7,939 | 35,916 | 2,297,630 | 99.96% |
| Random 64 | coop | 171 | 3 | 1,037 | 64,235 | 8,208,284 | 99.83% |
| Random 64 | coop-bands | 171 | 3 | 0 | 67,218 | 8,585,478 | 99.79% |
| Random 1024 | coop | 4,856 | 5 | 1,026 | 1,003,458 | 128,136,069 | 99.76% |
| Random 1024 | coop-bands | 4,856 | 5 | 0 | 1,007,224 | 128,463,442 | 99.64% |
| Random 1024 | coop128x1 | 4,856 | 5 | 4,095 | 1,006,527 | 128,528,903 | 99.76% |
| Random 1024 | coop32x0 | 4,856 | 5 | 0 | 4,017,743 | 128,463,442 | 99.92% |
| Random 1024 | coop64x0 | 4,856 | 5 | 0 | 2,010,653 | 128,463,442 | 99.83% |
| Random 1024 | coop64x1 | 4,856 | 5 | 8,188 | 2,010,595 | 128,528,903 | 99.88% |
| Coprime rotation | coop | 0 | 0 | 0 | 18,436 | 2,359,303 | 99.98% |
| Coprime rotation | coop-bands | 0 | 0 | 0 | 18,436 | 2,359,303 | 99.98% |
| Disjoint copy | coop-bands | 0 | 0 | 0 | 8,192 | 1,048,576 | 100.00% |
| Single cycle | coop | 0 | 0 | 0 | 2,553 | 326,403 | 99.88% |
| Single cycle | coop-bands | 0 | 0 | 0 | 2,553 | 326,403 | 99.88% |
| Random 64 seed 20261226 | coop | 57 | 1 | 1,005 | 4,092 | 519,086 | 99.10% |
| Random 64 seed 20261226 | coop-bands | 57 | 1 | 0 | 7,221 | 913,508 | 98.83% |
| Aligned 256 seed 20261226 | coop | 364 | 2 | 0 | 4,290 | 549,120 | 100.00% |
| Aligned 256 seed 20261226 | coop-bands | 364 | 2 | 0 | 4,290 | 549,120 | 100.00% |
| Random 64 seed 20261227 | coop | 0 | 0 | 0 | 4,135 | 520,826 | 98.40% |
| Random 64 seed 20261227 | coop-bands | 0 | 0 | 0 | 4,135 | 520,826 | 98.40% |
| Aligned 256 seed 20261227 | coop | 378 | 2 | 3,072 | 6,632 | 587,776 | 69.24% |
| Aligned 256 seed 20261227 | coop-bands | 378 | 2 | 0 | 4,576 | 585,728 | 100.00% |
| Random 64 seed 512 | coop | 59 | 1 | 975 | 3,589 | 455,498 | 99.15% |
| Random 64 seed 512 | coop-bands | 59 | 1 | 0 | 6,760 | 853,918 | 98.69% |
| Aligned 256 seed 512 | coop | 349 | 3 | 4,096 | 6,968 | 498,688 | 55.91% |
| Aligned 256 seed 512 | coop-bands | 349 | 3 | 0 | 3,888 | 497,664 | 100.00% |
| Capture-254 | coop-bands | 0 | 0 | 0 | 3,475,088 | 444,608,340 | 99.95% |
| Capture-261 | coop-bands | 0 | 0 | 0 | 2,311,073 | 295,672,606 | 99.95% |
| Capture-109 | coop-bands | 0 | 0 | 0 | 1,987,453 | 254,296,064 | 99.96% |
| Gaps 64 | coop | 0 | 0 | 0 | 280,213 | 35,320,116 | 98.47% |
| Gaps 64 | coop-bands | 0 | 0 | 0 | 280,213 | 35,320,116 | 98.47% |
| Random 256 | coop | 981 | 5 | 1,028 | 231,206 | 29,533,840 | 99.80% |
| Random 256 | coop-bands | 981 | 5 | 0 | 234,020 | 29,859,946 | 99.68% |
| Aligned 1024 | coop | 1,779 | 6 | 6,144 | 21,014 | 2,036,480 | 75.71% |
| Aligned 1024 | coop-bands | 1,779 | 6 | 0 | 15,870 | 2,031,360 | 100.00% |
| Aligned 1024 | coop128x1 | 1,779 | 6 | 9,216 | 24,086 | 2,427,648 | 78.74% |
| Aligned 1024 | coop32x0 | 1,779 | 6 | 0 | 63,480 | 2,031,360 | 100.00% |
| Aligned 1024 | coop64x0 | 1,779 | 6 | 0 | 31,740 | 2,031,360 | 100.00% |
| Aligned 1024 | coop64x1 | 1,779 | 6 | 12,288 | 42,028 | 2,427,648 | 90.25% |

</details>

### Intel(R) Arc(tm) A770 Graphics (DG2) — cooperative execution

| Layout | Route | Auto | Bands | Uniform | GPU auto | GPU bands | GPU uniform |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Equal swap | dag | 1.514 | 1.252 | — | 0.981 | 0.745 | — |
| Skew swap | snapshot | 1.509 | 1.546 | 1.517 | 1.068 | 1.010 | 1.009 |
| Near-equal swap | snapshot | 2.265 | 2.516 | 2.536 | 1.812 | 1.916 | 1.983 |
| Fibonacci swap | reuse | 2.830 | 2.784 | 21.163 | 2.352 | 2.216 | 2.587 |
| Three blocks | snapshot | 2.639 | 2.870 | 2.869 | 2.172 | 2.327 | 2.316 |
| Random 16 | reuse | 1.672 | 1.422 | 17.367 | 1.122 | 0.804 | 1.144 |
| Random 64 | reuse | 5.899 | 4.025 | 20.216 | 4.812 | 2.894 | 3.213 |
| Random 1024 | reuse | 97.209 | 67.896 | 85.995 | 75.542 | 43.614 | 45.638 |
| Coprime rotation | snapshot | 0.608 | 0.683 | 0.659 | 0.227 | 0.252 | 0.252 |
| Disjoint copy | waves | 0.611 | 0.552 | — | 0.238 | 0.124 | — |
| Single cycle | snapshot | 0.907 | 0.842 | 0.842 | 0.429 | 0.376 | 0.371 |
| Right shift 256 B | waves | 0.904 | 0.919 | — | 0.491 | 0.490 | — |
| Left shift 256 B | waves | 0.894 | 0.914 | — | 0.491 | 0.489 | — |
| Right shift 4096 B | waves | 2.062 | 2.079 | — | 1.659 | 1.658 | — |
| Left shift 4096 B | waves | 2.059 | 2.057 | — | 1.656 | 1.656 | — |
| Right shift 1048576 B | waves | 0.836 | 0.856 | — | 0.413 | 0.418 | — |
| Left shift 1048576 B | waves | 0.838 | 0.833 | — | 0.417 | 0.409 | — |
| Random 64 seed 20261226 | reuse | 2.423 | 0.997 | 16.685 | 1.704 | 0.267 | 0.642 |
| Aligned 256 seed 20261226 | reuse | 6.617 | 2.015 | 2.096 | 5.096 | 0.413 | 0.415 |
| Random 64 seed 20261227 | snapshot | 2.068 | 0.943 | 1.050 | 1.266 | 0.281 | 0.282 |
| Aligned 256 seed 20261227 | reuse | 6.681 | 2.259 | 15.101 | 5.101 | 0.267 | 0.637 |
| Random 64 seed 512 | reuse | 2.124 | 1.118 | 17.169 | 1.338 | 0.322 | 0.567 |
| Aligned 256 seed 512 | reuse | 6.801 | 1.977 | 15.300 | 4.939 | 0.346 | 0.708 |
| Capture-254 | waves | 75.320 | 49.876 | — | 66.576 | 47.478 | — |
| Capture-261 | waves | 57.597 | 39.177 | — | 51.532 | 36.917 | — |
| Capture-109 | waves | 43.733 | 31.597 | — | 39.292 | 30.137 | — |
| Gaps 64 | waves | 70.128 | 19.684 | 19.963 | 44.512 | 10.512 | 10.587 |
| Random 256 | reuse | 30.207 | 16.529 | 32.853 | 25.506 | 12.181 | 12.335 |
| Aligned 1024 | reuse | 28.306 | 8.461 | 20.114 | 20.832 | 1.165 | 1.540 |

<details>
<summary>All profiles and timings (ms)</summary>

| Layout | Profile | Plan | Schedule | Record | GPU | GPU min–max | First total | Total | Total min–max |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Equal swap | auto | 0.007 | 0.001 | 0.087 | 0.981 | 0.981–0.981 | 1.687 | 1.514 | 1.497–1.542 |
| Equal swap | coop-bands | 0.007 | 0.001 | 0.090 | 0.745 | 0.744–0.746 | 1.361 | 1.252 | 1.251–1.277 |
| Skew swap | auto | 0.007 | 0.011 | 0.053 | 1.068 | 1.064–1.125 | 1.647 | 1.509 | 1.481–1.607 |
| Skew swap | coop | 0.007 | 0.011 | 0.085 | 1.009 | 1.008–1.011 | 1.618 | 1.517 | 1.492–1.545 |
| Skew swap | coop-bands | 0.008 | 0.011 | 0.080 | 1.010 | 1.008–1.061 | 1.788 | 1.546 | 1.527–1.579 |
| Near-equal swap | auto | 0.008 | 0.021 | 0.113 | 1.812 | 1.654–1.897 | 4.163 | 2.265 | 2.091–2.533 |
| Near-equal swap | coop | 0.007 | 0.022 | 0.139 | 1.983 | 1.913–2.290 | 4.547 | 2.536 | 2.422–2.822 |
| Near-equal swap | coop-bands | 0.008 | 0.025 | 0.143 | 1.916 | 1.889–2.213 | 4.646 | 2.516 | 2.466–2.677 |
| Near-equal swap | coop-dag | 0.008 | 0.002 | 0.091 | 198.131 | 189.474–228.329 | 212.167 | 198.638 | 190.407–228.870 |
| Near-equal swap | dag | 0.008 | 0.002 | 0.091 | 17.383 | 16.899–19.418 | 43.534 | 17.934 | 17.448–19.898 |
| Fibonacci swap | auto | 0.011 | 0.027 | 0.087 | 2.352 | 2.340–2.453 | 2.974 | 2.830 | 2.825–3.060 |
| Fibonacci swap | coop | 0.012 | 0.027 | 18.099 | 2.587 | 2.586–2.702 | 20.703 | 21.163 | 21.115–21.386 |
| Fibonacci swap | coop-bands | 0.011 | 0.027 | 0.115 | 2.216 | 2.216–2.218 | 2.806 | 2.784 | 2.783–2.899 |
| Fibonacci swap | coop128x1 | 0.011 | 0.027 | 18.200 | 2.558 | 2.554–2.598 | 19.401 | 21.231 | 21.219–21.339 |
| Fibonacci swap | coop32x0 | 0.010 | 0.026 | 0.114 | 2.085 | 2.085–2.086 | 3.061 | 2.643 | 2.638–2.649 |
| Fibonacci swap | coop64x0 | 0.011 | 0.027 | 0.111 | 2.127 | 2.123–2.187 | 24.451 | 2.765 | 2.685–2.769 |
| Fibonacci swap | coop64x1 | 0.010 | 0.026 | 18.146 | 2.480 | 2.479–2.481 | 20.043 | 21.126 | 20.992–21.407 |
| Three blocks | auto | 0.009 | 0.025 | 0.063 | 2.172 | 2.169–2.180 | 2.840 | 2.639 | 2.631–2.644 |
| Three blocks | coop | 0.009 | 0.024 | 0.103 | 2.316 | 2.316–2.327 | 2.909 | 2.869 | 2.865–3.077 |
| Three blocks | coop-bands | 0.009 | 0.024 | 0.103 | 2.327 | 2.308–2.334 | 2.961 | 2.870 | 2.855–2.885 |
| Random 16 | auto | 0.021 | 0.070 | 0.104 | 1.122 | 1.119–1.122 | 1.879 | 1.672 | 1.666–1.674 |
| Random 16 | coop | 0.020 | 0.095 | 15.518 | 1.144 | 1.144–1.145 | 17.485 | 17.367 | 17.274–17.479 |
| Random 16 | coop-bands | 0.021 | 0.069 | 0.119 | 0.804 | 0.802–0.807 | 1.427 | 1.422 | 1.413–1.428 |
| Random 16 | coop128x1 | 0.018 | 0.066 | 16.203 | 1.118 | 1.117–1.118 | 17.111 | 17.994 | 17.840–18.439 |
| Random 16 | coop32x0 | 0.020 | 0.066 | 0.089 | 0.798 | 0.797–0.800 | 1.519 | 1.369 | 1.359–1.395 |
| Random 16 | coop64x0 | 0.018 | 0.067 | 0.089 | 0.787 | 0.783–0.790 | 1.538 | 1.397 | 1.351–1.441 |
| Random 16 | coop64x1 | 0.020 | 0.069 | 16.099 | 1.114 | 1.113–1.115 | 15.131 | 18.140 | 17.361–18.466 |
| Random 64 | auto | 0.062 | 0.417 | 0.249 | 4.812 | 4.811–4.832 | 6.506 | 5.899 | 5.820–5.921 |
| Random 64 | coop | 0.058 | 0.341 | 15.925 | 3.213 | 3.208–3.216 | 20.060 | 20.216 | 18.092–20.358 |
| Random 64 | coop-bands | 0.056 | 0.337 | 0.298 | 2.894 | 2.889–2.899 | 4.449 | 4.025 | 3.993–4.068 |
| Random 1024 | auto | 0.949 | 16.173 | 4.104 | 75.542 | 74.676–79.327 | 98.016 | 97.209 | 96.299–101.079 |
| Random 1024 | coop | 0.917 | 16.590 | 22.109 | 45.638 | 45.520–46.107 | 85.763 | 85.995 | 85.698–86.303 |
| Random 1024 | coop-bands | 0.965 | 15.832 | 6.868 | 43.614 | 42.083–44.138 | 69.295 | 67.896 | 66.729–68.778 |
| Random 1024 | coop128x1 | 0.966 | 16.188 | 22.429 | 45.516 | 45.376–46.662 | 85.501 | 86.202 | 85.836–86.315 |
| Random 1024 | coop32x0 | 0.955 | 16.033 | 6.863 | 42.472 | 41.928–43.484 | 70.735 | 67.059 | 66.708–67.815 |
| Random 1024 | coop64x0 | 0.945 | 16.415 | 6.863 | 42.405 | 42.168–42.878 | 68.421 | 67.584 | 67.062–67.908 |
| Random 1024 | coop64x1 | 0.969 | 15.514 | 22.282 | 44.155 | 43.532–44.168 | 83.119 | 83.833 | 82.408–85.023 |
| Coprime rotation | auto | 0.003 | 0.013 | 0.038 | 0.227 | 0.226–0.432 | 1.030 | 0.608 | 0.590–0.786 |
| Coprime rotation | coop | 0.003 | 0.011 | 0.048 | 0.252 | 0.250–0.253 | 1.181 | 0.659 | 0.628–0.662 |
| Coprime rotation | coop-bands | 0.007 | 0.015 | 0.066 | 0.252 | 0.251–0.253 | 0.954 | 0.683 | 0.681–0.691 |
| Coprime rotation | coop-dag | 0.004 | 0.001 | 0.046 | 49.994 | 49.993–83.437 | 2,022.739 | 50.733 | 50.713–84.214 |
| Coprime rotation | dag | 0.003 | 0.001 | 0.044 | 1.791 | 1.781–4.470 | 6.545 | 2.343 | 2.173–4.897 |
| Disjoint copy | auto | 0.007 | 0.004 | 0.030 | 0.238 | 0.225–0.244 | 0.638 | 0.611 | 0.586–0.899 |
| Disjoint copy | coop-bands | 0.007 | 0.003 | 0.057 | 0.124 | 0.120–0.126 | 10.883 | 0.552 | 0.534–0.564 |
| Single cycle | auto | 0.004 | 0.008 | 0.036 | 0.429 | 0.429–0.434 | 0.967 | 0.907 | 0.887–0.914 |
| Single cycle | coop | 0.004 | 0.008 | 0.051 | 0.371 | 0.345–0.378 | 1.098 | 0.842 | 0.813–0.893 |
| Single cycle | coop-bands | 0.004 | 0.007 | 0.054 | 0.376 | 0.371–0.394 | 0.921 | 0.842 | 0.822–0.868 |
| Right shift 256 B | auto | 0.007 | 0.004 | 0.039 | 0.491 | 0.489–0.512 | 0.929 | 0.904 | 0.885–0.919 |
| Right shift 256 B | coop-bands | 0.007 | 0.004 | 0.038 | 0.490 | 0.488–0.515 | 1.254 | 0.919 | 0.893–0.922 |
| Left shift 256 B | auto | 0.007 | 0.004 | 0.039 | 0.491 | 0.488–0.514 | 1.090 | 0.894 | 0.884–0.927 |
| Left shift 256 B | coop-bands | 0.007 | 0.004 | 0.034 | 0.489 | 0.488–0.515 | 0.893 | 0.914 | 0.878–0.930 |
| Right shift 4096 B | auto | 0.007 | 0.004 | 0.040 | 1.659 | 1.655–1.661 | 2.376 | 2.062 | 2.048–2.063 |
| Right shift 4096 B | coop-bands | 0.007 | 0.004 | 0.041 | 1.658 | 1.650–1.663 | 2.082 | 2.079 | 2.035–2.085 |
| Left shift 4096 B | auto | 0.007 | 0.003 | 0.042 | 1.656 | 1.648–1.667 | 2.298 | 2.059 | 2.055–2.059 |
| Left shift 4096 B | coop-bands | 0.007 | 0.003 | 0.042 | 1.656 | 1.654–1.663 | 2.069 | 2.057 | 2.056–2.064 |
| Right shift 1048576 B | auto | 0.007 | 0.004 | 0.043 | 0.413 | 0.407–0.417 | 1.059 | 0.836 | 0.834–0.902 |
| Right shift 1048576 B | coop-bands | 0.007 | 0.004 | 0.044 | 0.418 | 0.403–0.429 | 0.924 | 0.856 | 0.817–0.916 |
| Left shift 1048576 B | auto | 0.007 | 0.004 | 0.035 | 0.417 | 0.416–0.422 | 0.850 | 0.838 | 0.836–0.847 |
| Left shift 1048576 B | coop-bands | 0.007 | 0.004 | 0.044 | 0.409 | 0.408–0.424 | 1.070 | 0.833 | 0.805–0.840 |
| Random 64 seed 20261226 | auto | 0.047 | 0.135 | 0.190 | 1.704 | 1.248–1.705 | 2.697 | 2.423 | 1.972–2.444 |
| Random 64 seed 20261226 | coop | 0.040 | 0.130 | 15.431 | 0.642 | 0.582–0.657 | 16.934 | 16.685 | 16.064–16.687 |
| Random 64 seed 20261226 | coop-bands | 0.043 | 0.131 | 0.136 | 0.267 | 0.265–0.276 | 1.061 | 0.997 | 0.950–0.997 |
| Aligned 256 seed 20261226 | auto | 0.092 | 0.662 | 0.409 | 5.096 | 5.094–5.223 | 7.795 | 6.617 | 6.597–6.726 |
| Aligned 256 seed 20261226 | coop | 0.084 | 0.658 | 0.448 | 0.415 | 0.402–0.418 | 2.137 | 2.096 | 2.074–2.099 |
| Aligned 256 seed 20261226 | coop-bands | 0.085 | 0.667 | 0.441 | 0.413 | 0.402–0.415 | 2.970 | 2.015 | 1.987–2.040 |
| Random 64 seed 20261227 | auto | 0.033 | 0.110 | 0.159 | 1.266 | 0.971–1.314 | 2.632 | 2.068 | 1.686–2.117 |
| Random 64 seed 20261227 | coop | 0.035 | 0.111 | 0.107 | 0.282 | 0.278–0.284 | 1.140 | 1.050 | 1.020–1.251 |
| Random 64 seed 20261227 | coop-bands | 0.035 | 0.113 | 0.110 | 0.281 | 0.215–0.283 | 1.030 | 0.943 | 0.913–1.005 |
| Aligned 256 seed 20261227 | auto | 0.092 | 0.662 | 0.443 | 5.101 | 4.774–5.111 | 8.225 | 6.681 | 6.284–7.149 |
| Aligned 256 seed 20261227 | coop | 0.095 | 0.656 | 13.270 | 0.637 | 0.610–0.637 | 15.270 | 15.101 | 14.951–15.657 |
| Aligned 256 seed 20261227 | coop-bands | 0.093 | 1.050 | 0.428 | 0.267 | 0.267–0.277 | 2.374 | 2.259 | 1.890–2.343 |
| Random 64 seed 512 | auto | 0.048 | 0.138 | 0.186 | 1.338 | 1.274–1.409 | 3.359 | 2.124 | 2.024–2.234 |
| Random 64 seed 512 | coop | 0.038 | 0.130 | 16.041 | 0.567 | 0.560–0.572 | 17.087 | 17.169 | 14.995–17.307 |
| Random 64 seed 512 | coop-bands | 0.037 | 0.129 | 0.136 | 0.322 | 0.268–0.341 | 1.108 | 1.118 | 1.040–1.181 |
| Aligned 256 seed 512 | auto | 0.095 | 1.023 | 0.383 | 4.939 | 4.803–5.214 | 8.457 | 6.801 | 6.257–7.077 |
| Aligned 256 seed 512 | coop | 0.091 | 0.669 | 13.402 | 0.708 | 0.705–0.724 | 15.458 | 15.300 | 15.138–16.140 |
| Aligned 256 seed 512 | coop-bands | 0.089 | 0.659 | 0.477 | 0.346 | 0.346–0.364 | 2.520 | 1.977 | 1.963–2.450 |
| Capture-254 | auto | 0.409 | 0.866 | 6.813 | 66.576 | 65.934–69.020 | 74.740 | 75.320 | 74.521–77.908 |
| Capture-254 | coop-bands | 0.326 | 0.846 | 0.845 | 47.478 | 45.142–49.256 | 37.687 | 49.876 | 47.638–52.194 |
| Capture-261 | auto | 0.326 | 0.589 | 4.475 | 51.532 | 50.553–52.987 | 60.018 | 57.597 | 56.621–59.038 |
| Capture-261 | coop-bands | 0.329 | 0.592 | 0.641 | 36.917 | 36.279–37.919 | 38.790 | 39.177 | 38.237–39.904 |
| Capture-109 | auto | 0.173 | 0.350 | 3.273 | 39.292 | 38.604–39.847 | 45.264 | 43.733 | 42.763–44.283 |
| Capture-109 | coop-bands | 0.171 | 0.355 | 0.514 | 30.137 | 29.853–30.364 | 26.557 | 31.597 | 31.326–32.082 |
| Gaps 64 | auto | 0.139 | 6.378 | 13.970 | 44.512 | 44.448–44.532 | 68.460 | 70.128 | 69.750–70.154 |
| Gaps 64 | coop | 0.142 | 6.373 | 2.259 | 10.587 | 10.514–10.946 | 20.143 | 19.963 | 19.695–20.159 |
| Gaps 64 | coop-bands | 0.136 | 6.365 | 2.239 | 10.512 | 10.493–10.968 | 19.890 | 19.684 | 19.680–20.145 |
| Random 256 | auto | 0.210 | 2.734 | 1.142 | 25.506 | 25.436–25.535 | 31.726 | 30.207 | 29.718–30.559 |
| Random 256 | coop | 0.213 | 2.069 | 17.267 | 12.335 | 12.334–12.888 | 34.127 | 32.853 | 32.473–32.888 |
| Random 256 | coop-bands | 0.214 | 2.076 | 1.531 | 12.181 | 12.113–12.212 | 18.731 | 16.529 | 16.390–17.218 |
| Aligned 1024 | auto | 0.354 | 4.485 | 1.330 | 20.832 | 20.831–20.836 | 28.769 | 28.306 | 28.205–28.306 |
| Aligned 1024 | coop | 0.348 | 4.187 | 13.436 | 1.540 | 1.532–1.542 | 19.401 | 20.114 | 18.633–20.337 |
| Aligned 1024 | coop-bands | 0.357 | 4.420 | 2.024 | 1.165 | 1.154–1.213 | 7.303 | 8.461 | 8.366–8.521 |
| Aligned 1024 | coop128x1 | 0.353 | 2.850 | 13.572 | 1.514 | 1.503–1.578 | 18.592 | 18.790 | 18.770–22.893 |
| Aligned 1024 | coop32x0 | 0.349 | 2.841 | 2.035 | 1.149 | 1.143–1.197 | 9.487 | 6.814 | 6.774–6.863 |
| Aligned 1024 | coop64x0 | 0.351 | 2.840 | 2.026 | 1.152 | 1.149–1.153 | 7.043 | 6.804 | 6.797–6.935 |
| Aligned 1024 | coop64x1 | 0.354 | 2.855 | 13.771 | 1.512 | 1.509–1.513 | 20.706 | 18.880 | 18.639–19.216 |

</details>

<details>
<summary>Writes, scratch and command counts</summary>

| Layout | Profile | Managed B | Scratch writes B | Peak B | Metadata B | WA | Commands | Barriers |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Equal swap | auto | 134,217,728 | 0 | 0 | 328 | 1.000000000 | 1 | 2 |
| Equal swap | coop-bands | 134,217,728 | 0 | 0 | 56 | 1.000000000 | 1 | 2 |
| Skew swap | auto | 67,108,868 | 1,048,324 | 1,048,324 | 0 | 1.015621244 | 7 | 7 |
| Skew swap | coop | 67,108,868 | 1,048,324 | 1,048,324 | 240 | 1.015621244 | 5 | 7 |
| Skew swap | coop-bands | 67,108,868 | 1,048,324 | 1,048,324 | 240 | 1.015621244 | 5 | 7 |
| Near-equal swap | auto | 134,217,732 | 67,108,868 | 1,048,576 | 0 | 1.500000015 | 69 | 68 |
| Near-equal swap | coop | 134,217,732 | 67,108,868 | 1,048,576 | 4,336 | 1.500000015 | 67 | 68 |
| Near-equal swap | coop-bands | 134,217,732 | 67,108,868 | 1,048,576 | 4,336 | 1.500000015 | 67 | 68 |
| Near-equal swap | coop-dag | 134,217,732 | 1,040,448 | 1,040,448 | 664 | 1.007751941 | 2 | 3 |
| Near-equal swap | dag | 134,217,732 | 1,040,448 | 1,040,448 | 664 | 1.007751941 | 2 | 3 |
| Fibonacci swap | auto | 126,884,808 | 31,039,212 | 1,024,988 | 0 | 1.634295226 | 37 | 37 |
| Fibonacci swap | coop | 126,884,808 | 4,020 | 4,020 | 4,148,384 | 1.313123905 | 5 | 6 |
| Fibonacci swap | coop-bands | 126,884,808 | 785,672 | 785,672 | 2,608 | 1.321212923 | 5 | 6 |
| Fibonacci swap | coop128x1 | 126,884,808 | 16,072 | 16,072 | 4,244,800 | 1.313248627 | 5 | 6 |
| Fibonacci swap | coop32x0 | 126,884,808 | 785,672 | 785,672 | 2,608 | 1.321212923 | 5 | 6 |
| Fibonacci swap | coop64x0 | 126,884,808 | 785,672 | 785,672 | 2,608 | 1.321212923 | 5 | 6 |
| Fibonacci swap | coop64x1 | 126,884,808 | 32,140 | 32,140 | 4,373,344 | 1.313414908 | 5 | 6 |
| Three blocks | auto | 123,033,016 | 11,184,816 | 1,048,576 | 0 | 1.090909061 | 17 | 17 |
| Three blocks | coop | 123,033,016 | 11,184,816 | 1,048,576 | 1,872 | 1.090909061 | 14 | 15 |
| Three blocks | coop-bands | 123,033,016 | 11,184,816 | 1,048,576 | 1,872 | 1.090909061 | 14 | 15 |
| Random 16 | auto | 43,992,712 | 8,095,232 | 1,039,584 | 0 | 1.414129495 | 59 | 44 |
| Random 16 | coop | 43,992,712 | 3,976 | 3,976 | 4,097,912 | 1.194460933 | 4 | 5 |
| Random 16 | coop-bands | 43,992,712 | 936,448 | 936,448 | 4,352 | 1.219776506 | 4 | 5 |
| Random 16 | coop128x1 | 43,992,712 | 15,884 | 15,884 | 4,193,176 | 1.194784222 | 4 | 5 |
| Random 16 | coop32x0 | 43,992,712 | 936,448 | 936,448 | 4,352 | 1.219776506 | 4 | 5 |
| Random 16 | coop64x0 | 43,992,712 | 936,448 | 936,448 | 4,352 | 1.219776506 | 4 | 5 |
| Random 16 | coop64x1 | 43,992,712 | 31,756 | 31,756 | 4,320,152 | 1.195215129 | 4 | 5 |
| Random 64 | auto | 156,551,756 | 31,956,668 | 1,017,580 | 0 | 1.484692676 | 306 | 239 |
| Random 64 | coop | 156,551,756 | 1,375,664 | 1,013,192 | 4,197,952 | 1.243836635 | 9 | 10 |
| Random 64 | coop-bands | 156,551,756 | 2,385,244 | 1,013,728 | 22,976 | 1.251788089 | 9 | 10 |
| Random 1024 | auto | 2,732,926,944 | 512,937,128 | 917,504 | 0 | 1.461504181 | 7,581 | 6,479 |
| Random 1024 | coop | 2,732,926,944 | 4,096 | 4,096 | 4,717,512 | 1.230547569 | 7 | 8 |
| Random 1024 | coop-bands | 2,732,926,944 | 916,640 | 916,640 | 614,128 | 1.230958457 | 7 | 8 |
| Random 1024 | coop128x1 | 2,732,926,944 | 16,380 | 16,380 | 4,815,720 | 1.230553100 | 7 | 8 |
| Random 1024 | coop32x0 | 2,732,926,944 | 916,640 | 916,640 | 614,128 | 1.230958457 | 7 | 8 |
| Random 1024 | coop64x0 | 2,732,926,944 | 916,640 | 916,640 | 614,128 | 1.230958457 | 7 | 8 |
| Random 1024 | coop64x1 | 2,732,926,944 | 32,752 | 32,752 | 4,946,696 | 1.230560472 | 7 | 8 |
| Coprime rotation | auto | 16,777,212 | 8,388,608 | 1,048,576 | 0 | 1.500000119 | 13 | 12 |
| Coprime rotation | coop | 16,777,212 | 8,388,608 | 1,048,576 | 752 | 1.500000119 | 11 | 12 |
| Coprime rotation | coop-bands | 16,777,212 | 8,388,608 | 1,048,576 | 752 | 1.500000119 | 11 | 12 |
| Coprime rotation | coop-dag | 16,777,212 | 1,048,576 | 1,048,576 | 664 | 1.062500015 | 2 | 3 |
| Coprime rotation | dag | 16,777,212 | 1,048,576 | 1,048,576 | 664 | 1.062500015 | 2 | 3 |
| Disjoint copy | auto | 16,777,216 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Disjoint copy | coop-bands | 16,777,216 | 0 | 0 | 48 | 1.000000000 | 1 | 2 |
| Single cycle | auto | 16,777,216 | 1,048,324 | 1,048,324 | 0 | 1.062484980 | 7 | 7 |
| Single cycle | coop | 16,777,216 | 1,048,324 | 1,048,324 | 240 | 1.062484980 | 5 | 7 |
| Single cycle | coop-bands | 16,777,216 | 1,048,324 | 1,048,324 | 240 | 1.062484980 | 5 | 7 |
| Right shift 256 B | auto | 67,108,864 | 1,048,320 | 1,048,320 | 0 | 1.015621185 | 2 | 4 |
| Right shift 256 B | coop-bands | 67,108,864 | 1,048,320 | 1,048,320 | 0 | 1.015621185 | 2 | 4 |
| Left shift 256 B | auto | 67,108,864 | 1,048,320 | 1,048,320 | 0 | 1.015621185 | 2 | 4 |
| Left shift 256 B | coop-bands | 67,108,864 | 1,048,320 | 1,048,320 | 0 | 1.015621185 | 2 | 4 |
| Right shift 4096 B | auto | 67,108,864 | 1,048,576 | 1,048,576 | 0 | 1.015625000 | 2 | 4 |
| Right shift 4096 B | coop-bands | 67,108,864 | 1,048,576 | 1,048,576 | 0 | 1.015625000 | 2 | 4 |
| Left shift 4096 B | auto | 67,108,864 | 1,048,576 | 1,048,576 | 0 | 1.015625000 | 2 | 4 |
| Left shift 4096 B | coop-bands | 67,108,864 | 1,048,576 | 1,048,576 | 0 | 1.015625000 | 2 | 4 |
| Right shift 1048576 B | auto | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Right shift 1048576 B | coop-bands | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Left shift 1048576 B | auto | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Left shift 1048576 B | coop-bands | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Random 64 seed 20261226 | auto | 7,380,588 | 2,610,116 | 1,043,916 | 0 | 1.718272671 | 185 | 117 |
| Random 64 seed 20261226 | coop | 7,380,588 | 3,976 | 3,976 | 4,117,472 | 1.270050090 | 3 | 4 |
| Random 64 seed 20261226 | coop-bands | 7,380,588 | 1,043,916 | 1,043,916 | 11,608 | 1.448906403 | 3 | 4 |
| Aligned 256 seed 20261226 | auto | 29,597,696 | 7,761,920 | 1,048,576 | 0 | 1.629623012 | 656 | 507 |
| Aligned 256 seed 20261226 | coop | 29,597,696 | 1,048,576 | 1,048,576 | 45,816 | 1.336787565 | 7 | 9 |
| Aligned 256 seed 20261226 | coop-bands | 29,597,696 | 1,048,576 | 1,048,576 | 45,816 | 1.336787565 | 7 | 9 |
| Random 64 seed 20261227 | auto | 5,650,576 | 1,041,632 | 1,041,632 | 0 | 1.184340853 | 127 | 66 |
| Random 64 seed 20261227 | coop | 5,650,576 | 1,041,632 | 1,041,632 | 8,912 | 1.184340853 | 3 | 4 |
| Random 64 seed 20261227 | coop-bands | 5,650,576 | 1,041,632 | 1,041,632 | 8,912 | 1.184340853 | 3 | 4 |
| Aligned 256 seed 20261227 | auto | 29,573,120 | 8,331,264 | 1,040,384 | 0 | 1.701102941 | 672 | 502 |
| Aligned 256 seed 20261227 | coop | 29,573,120 | 0 | 0 | 4,314,280 | 1.327205882 | 3 | 4 |
| Aligned 256 seed 20261227 | coop-bands | 29,573,120 | 1,040,384 | 1,040,384 | 45,144 | 1.373897059 | 4 | 5 |
| Random 64 seed 512 | auto | 6,940,524 | 2,369,444 | 1,046,228 | 0 | 1.657371823 | 194 | 120 |
| Random 64 seed 512 | coop | 6,940,524 | 3,900 | 3,900 | 4,026,416 | 1.236254804 | 3 | 4 |
| Random 64 seed 512 | coop-bands | 6,940,524 | 1,046,228 | 1,046,228 | 11,928 | 1.421811302 | 3 | 4 |
| Aligned 256 seed 512 | auto | 28,733,440 | 6,909,952 | 1,040,384 | 0 | 1.556986939 | 625 | 485 |
| Aligned 256 seed 512 | coop | 28,733,440 | 12,288 | 12,288 | 4,291,992 | 1.255680802 | 6 | 7 |
| Aligned 256 seed 512 | coop-bands | 28,733,440 | 1,052,672 | 1,040,384 | 45,592 | 1.301127214 | 7 | 8 |
| Capture-254 | auto | 4,023,140,352 | 0 | 0 | 0 | 1.000000000 | 3,132 | 75 |
| Capture-254 | coop-bands | 4,023,140,352 | 0 | 0 | 150,336 | 1.000000000 | 74 | 75 |
| Capture-261 | auto | 4,027,624,448 | 0 | 0 | 0 | 1.000000000 | 2,321 | 60 |
| Capture-261 | coop-bands | 4,027,624,448 | 0 | 0 | 111,360 | 1.000000000 | 61 | 62 |
| Capture-109 | auto | 4,072,341,504 | 0 | 0 | 0 | 1.000000000 | 1,802 | 143 |
| Capture-109 | coop-bands | 4,072,341,504 | 0 | 0 | 86,448 | 1.000000000 | 144 | 145 |
| Gaps 64 | auto | 146,407,780 | 0 | 0 | 0 | 1.000000000 | 9,033 | 505 |
| Gaps 64 | coop | 146,407,780 | 0 | 0 | 433,584 | 1.000000000 | 496 | 497 |
| Gaps 64 | coop-bands | 146,407,780 | 0 | 0 | 433,584 | 1.000000000 | 496 | 497 |
| Random 256 | auto | 665,069,244 | 120,524,072 | 917,504 | 0 | 1.440233071 | 1,704 | 1,433 |
| Random 256 | coop | 665,069,244 | 9,856 | 4,496 | 4,334,616 | 1.219293616 | 33 | 34 |
| Random 256 | coop-bands | 665,069,244 | 923,200 | 917,456 | 138,536 | 1.220968055 | 35 | 36 |
| Aligned 1024 | auto | 126,603,264 | 31,469,568 | 1,028,096 | 0 | 1.643751597 | 2,244 | 2,003 |
| Aligned 1024 | coop | 126,603,264 | 16,384 | 1,028,096 | 4,541,696 | 1.316679445 | 17 | 19 |
| Aligned 1024 | coop-bands | 126,603,264 | 1,040,384 | 1,028,096 | 172,120 | 1.327327711 | 18 | 20 |
| Aligned 1024 | coop128x1 | 126,603,264 | 32,768 | 1,028,096 | 4,640,000 | 1.316849817 | 18 | 20 |
| Aligned 1024 | coop32x0 | 126,603,264 | 1,040,384 | 1,028,096 | 172,120 | 1.327327711 | 18 | 20 |
| Aligned 1024 | coop64x0 | 126,603,264 | 1,040,384 | 1,028,096 | 172,120 | 1.327327711 | 18 | 20 |
| Aligned 1024 | coop64x1 | 126,603,264 | 45,056 | 1,028,096 | 4,738,304 | 1.316977596 | 18 | 20 |

</details>

<details>
<summary>Cooperative shader work assignment</summary>

| Layout | Profile | Rotations | Batches | Tail WGs | Logical WGs | Active lanes | Fill |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Equal swap | coop-bands | 1 | 1 | 0 | 32,768 | 4,194,304 | 100.00% |
| Skew swap | coop | 0 | 0 | 0 | 2,523 | 322,563 | 99.88% |
| Skew swap | coop-bands | 0 | 0 | 0 | 2,523 | 322,563 | 99.88% |
| Near-equal swap | coop | 0 | 0 | 0 | 133,124 | 17,039,425 | 100.00% |
| Near-equal swap | coop-bands | 0 | 0 | 0 | 133,124 | 17,039,425 | 100.00% |
| Fibonacci swap | coop | 33 | 3 | 1,005 | 60,098 | 7,691,943 | 99.99% |
| Fibonacci swap | coop-bands | 33 | 3 | 0 | 62,165 | 7,956,221 | 99.99% |
| Fibonacci swap | coop128x1 | 33 | 3 | 4,018 | 63,111 | 8,077,614 | 99.99% |
| Fibonacci swap | coop32x0 | 33 | 3 | 0 | 248,645 | 7,956,221 | 99.99% |
| Fibonacci swap | coop64x0 | 33 | 3 | 0 | 124,326 | 7,956,221 | 99.99% |
| Fibonacci swap | coop64x1 | 33 | 3 | 8,035 | 126,221 | 8,077,614 | 99.99% |
| Three blocks | coop | 0 | 0 | 0 | 27,311 | 3,495,274 | 99.98% |
| Three blocks | coop-bands | 0 | 0 | 0 | 27,311 | 3,495,274 | 99.98% |
| Random 16 | coop | 29 | 2 | 994 | 14,990 | 1,916,682 | 99.89% |
| Random 16 | coop-bands | 29 | 2 | 0 | 17,666 | 2,257,920 | 99.85% |
| Random 16 | coop128x1 | 29 | 2 | 3,971 | 17,967 | 2,297,630 | 99.91% |
| Random 16 | coop32x0 | 29 | 2 | 0 | 70,585 | 2,257,920 | 99.96% |
| Random 16 | coop64x0 | 29 | 2 | 0 | 35,305 | 2,257,920 | 99.93% |
| Random 16 | coop64x1 | 29 | 2 | 7,939 | 35,916 | 2,297,630 | 99.96% |
| Random 64 | coop | 171 | 3 | 1,037 | 64,235 | 8,208,284 | 99.83% |
| Random 64 | coop-bands | 171 | 3 | 0 | 67,218 | 8,585,478 | 99.79% |
| Random 1024 | coop | 4,856 | 5 | 1,026 | 1,003,458 | 128,136,069 | 99.76% |
| Random 1024 | coop-bands | 4,856 | 5 | 0 | 1,007,224 | 128,463,442 | 99.64% |
| Random 1024 | coop128x1 | 4,856 | 5 | 4,095 | 1,006,527 | 128,528,903 | 99.76% |
| Random 1024 | coop32x0 | 4,856 | 5 | 0 | 4,017,743 | 128,463,442 | 99.92% |
| Random 1024 | coop64x0 | 4,856 | 5 | 0 | 2,010,653 | 128,463,442 | 99.83% |
| Random 1024 | coop64x1 | 4,856 | 5 | 8,188 | 2,010,595 | 128,528,903 | 99.88% |
| Coprime rotation | coop | 0 | 0 | 0 | 18,436 | 2,359,303 | 99.98% |
| Coprime rotation | coop-bands | 0 | 0 | 0 | 18,436 | 2,359,303 | 99.98% |
| Disjoint copy | coop-bands | 0 | 0 | 0 | 8,192 | 1,048,576 | 100.00% |
| Single cycle | coop | 0 | 0 | 0 | 2,553 | 326,403 | 99.88% |
| Single cycle | coop-bands | 0 | 0 | 0 | 2,553 | 326,403 | 99.88% |
| Random 64 seed 20261226 | coop | 57 | 1 | 1,005 | 4,092 | 519,086 | 99.10% |
| Random 64 seed 20261226 | coop-bands | 57 | 1 | 0 | 7,221 | 913,508 | 98.83% |
| Aligned 256 seed 20261226 | coop | 364 | 2 | 0 | 4,290 | 549,120 | 100.00% |
| Aligned 256 seed 20261226 | coop-bands | 364 | 2 | 0 | 4,290 | 549,120 | 100.00% |
| Random 64 seed 20261227 | coop | 0 | 0 | 0 | 4,135 | 520,826 | 98.40% |
| Random 64 seed 20261227 | coop-bands | 0 | 0 | 0 | 4,135 | 520,826 | 98.40% |
| Aligned 256 seed 20261227 | coop | 378 | 2 | 3,072 | 6,632 | 587,776 | 69.24% |
| Aligned 256 seed 20261227 | coop-bands | 378 | 2 | 0 | 4,576 | 585,728 | 100.00% |
| Random 64 seed 512 | coop | 59 | 1 | 975 | 3,589 | 455,498 | 99.15% |
| Random 64 seed 512 | coop-bands | 59 | 1 | 0 | 6,760 | 853,918 | 98.69% |
| Aligned 256 seed 512 | coop | 349 | 3 | 4,096 | 6,968 | 498,688 | 55.91% |
| Aligned 256 seed 512 | coop-bands | 349 | 3 | 0 | 3,888 | 497,664 | 100.00% |
| Capture-254 | coop-bands | 0 | 0 | 0 | 3,475,088 | 444,608,340 | 99.95% |
| Capture-261 | coop-bands | 0 | 0 | 0 | 2,311,073 | 295,672,606 | 99.95% |
| Capture-109 | coop-bands | 0 | 0 | 0 | 1,987,453 | 254,296,064 | 99.96% |
| Gaps 64 | coop | 0 | 0 | 0 | 280,213 | 35,320,116 | 98.47% |
| Gaps 64 | coop-bands | 0 | 0 | 0 | 280,213 | 35,320,116 | 98.47% |
| Random 256 | coop | 981 | 5 | 1,028 | 231,206 | 29,533,840 | 99.80% |
| Random 256 | coop-bands | 981 | 5 | 0 | 234,020 | 29,859,946 | 99.68% |
| Aligned 1024 | coop | 1,779 | 6 | 6,144 | 21,014 | 2,036,480 | 75.71% |
| Aligned 1024 | coop-bands | 1,779 | 6 | 0 | 15,870 | 2,031,360 | 100.00% |
| Aligned 1024 | coop128x1 | 1,779 | 6 | 9,216 | 24,086 | 2,427,648 | 78.74% |
| Aligned 1024 | coop32x0 | 1,779 | 6 | 0 | 63,480 | 2,031,360 | 100.00% |
| Aligned 1024 | coop64x0 | 1,779 | 6 | 0 | 31,740 | 2,031,360 | 100.00% |
| Aligned 1024 | coop64x1 | 1,779 | 6 | 12,288 | 42,028 | 2,427,648 | 90.25% |

</details>

<!-- cooperative:end -->

### Zero external scratch for short shifts

The 64 MiB shifts below have just 64 independent residue chains. Without external saves both recorders dispatch one workgroup. Auto uses 64 active lanes. The cooperative version streams 8 KiB stripes through shared memory, enabling all 128 lanes to work on a full stripe. Neither writes external scratch. With a 1 MiB grant in the main comparison, the tiled Move already uses shared stripes and multiple groups.

<!-- cooperative-shifts:start -->

### NVIDIA GeForce RTX 5060 Ti — zero-grant shifts

| Layout | Route | Auto | Bands | GPU auto | GPU bands |
| --- | --- | --- | --- | --- | --- |
| Right shift 256 B | waves | 62.047 | 8.748 | 61.736 | 8.473 |
| Left shift 256 B | waves | 86.176 | 9.683 | 85.846 | 9.400 |

<details>
<summary>All profiles and timings (ms)</summary>

| Layout | Profile | Plan | Schedule | Record | GPU | GPU min–max | First total | Total | Total min–max |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Right shift 256 B | auto | 0.007 | 0.004 | 0.226 | 61.736 | 61.575–61.977 | 93.099 | 62.047 | 61.969–62.284 |
| Right shift 256 B | coop-bands | 0.007 | 0.004 | 0.223 | 8.473 | 8.472–8.480 | 49.186 | 8.748 | 8.740–8.788 |
| Left shift 256 B | auto | 0.007 | 0.004 | 0.226 | 85.846 | 85.208–86.265 | 125.331 | 86.176 | 85.567–86.569 |
| Left shift 256 B | coop-bands | 0.007 | 0.004 | 0.228 | 9.400 | 9.399–9.402 | 40.128 | 9.683 | 9.682–9.695 |

</details>

<details>
<summary>Writes, scratch and command counts</summary>

| Layout | Profile | Managed B | Scratch writes B | Peak B | Metadata B | WA | Commands | Barriers |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Right shift 256 B | auto | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Right shift 256 B | coop-bands | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Left shift 256 B | auto | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Left shift 256 B | coop-bands | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |

</details>

### Intel(R) Arc(tm) A770 Graphics (DG2) — zero-grant shifts

| Layout | Route | Auto | Bands | GPU auto | GPU bands |
| --- | --- | --- | --- | --- | --- |
| Right shift 256 B | waves | 122.193 | 23.374 | 121.599 | 23.062 |
| Left shift 256 B | waves | 121.972 | 23.344 | 121.612 | 22.980 |

<details>
<summary>All profiles and timings (ms)</summary>

| Layout | Profile | Plan | Schedule | Record | GPU | GPU min–max | First total | Total | Total min–max |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Right shift 256 B | auto | 0.007 | 0.004 | 0.042 | 121.599 | 121.587–121.608 | 122.500 | 122.193 | 121.987–122.224 |
| Right shift 256 B | coop-bands | 0.007 | 0.004 | 0.045 | 23.062 | 22.986–23.064 | 46.657 | 23.374 | 23.356–23.391 |
| Left shift 256 B | auto | 0.007 | 0.004 | 0.051 | 121.612 | 121.605–124.497 | 122.937 | 121.972 | 121.927–124.820 |
| Left shift 256 B | coop-bands | 0.008 | 0.004 | 0.046 | 22.980 | 22.977–22.985 | 23.473 | 23.344 | 23.319–23.406 |

</details>

<details>
<summary>Writes, scratch and command counts</summary>

| Layout | Profile | Managed B | Scratch writes B | Peak B | Metadata B | WA | Commands | Barriers |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Right shift 256 B | auto | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Right shift 256 B | coop-bands | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Left shift 256 B | auto | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |
| Left shift 256 B | coop-bands | 67,108,864 | 0 | 0 | 0 | 1.000000000 | 1 | 2 |

</details>

<!-- cooperative-shifts:end -->

## Shared memory DAG

Each workgroup processes a whole cycle or open path at a time. The four shared columns show **median total milliseconds** for different per-workgroup capacity limits. Both tested devices allow 48 KiB. Each shared run has **WA 1.000000**, zero external scratch and one dispatch. Shared-memory reads and writes are excluded from WA. The external column uses a fresh direct DAG measurement with a 4 KiB external grant and WA cap 2.000. Expand the tables for actual storage, writes and GPU timestamps.

The RTX uses 128 lanes for shared movement. The Arc uses 128 lanes below 128 workgroups and 16 lanes otherwise. The original 128-lane shader intermittently left words unchanged in Random 16 with 4 KiB external on Mesa 26.2.4. A 16-lane diagnostic run passed 201 consecutive trials of that input, but using 16 lanes for sparse dispatches caused device loss on long paths. The cutoff is empirical. Above 2,048 segments, the Arc uses a one-frame cursor because the eight-frame version intermittently failed verification on Gaps 64 and Aligned 256. The Arc results below use the revised shader selection.

The driver ran the same six fixtures in seeded profile order with a fresh process per profile. Each process recorded one first trial and three repeated trials. The first trial includes pipeline creation. Every trial checked destinations, holes and guards against the original backing snapshot. The earlier zero-grant results appear under [Scratch and WA controls](#scratch-and-wa-controls).

**Storage scope.** With 512 B per workgroup, Near-equal swap and Coprime rotation each dispatch one group (512 B total), Three blocks dispatches two (1 KiB total), and each shift dispatches 1,024 (512 KiB summed across groups). At 4 KiB per group each shift sums to 4 MiB. The external DAG has a single 4 KiB grant for the whole operation. The tables report the declared shared array size times the group count as “Sum B”. Only concurrently resident workgroups need storage at the same time, and hardware can round the allocation. Peak physical shared memory was not measured.

All 192 shared trials passed verification, including the large Near-equal swap and Three blocks cases that previously lost the device at unit WA. On the smaller Near-equal swap the earlier zero-grant single worker took 40.531 ms on the RTX. Shared execution with 512 B took 0.784 ms. For a single long cycle, the external DAG can spread work over multiple workgroups and was faster at the cost of additional writes. Both shift directions have many independent paths. Shared execution with 4 KiB beat the external DAG on both GPUs for these inputs.

A larger array can increase the number of segments beyond the available lanes. Each extra segment needs another lookup and save. Using the full 48 KiB was slower than 4 KiB on every measured layout on both devices. The device limit describes capacity, and the best measured cap varies with the layout.

<!-- shared:start -->

### NVIDIA GeForce RTX 5060 Ti

| Layout | 512 B | 4 KiB | 16 KiB | Device limit | External 4 KiB | External WA |
| --- | --- | --- | --- | --- | --- | --- |
| Near-equal swap | 265.767 | 270.510 | 464.545 | 710.299 | 54.539 | 1.000031 |
| Near-equal swap, small | 0.784 | 0.828 | 1.245 | 1.858 | 0.483 | 1.015396 |
| Coprime rotation | 43.231 | 36.135 | 56.957 | 87.418 | 7.882 | 1.000244 |
| Three blocks | 255.596 | 250.207 | 261.001 | 349.484 | 53.833 | 1.000033 |
| Right shift 4096 B | 5.276 | 5.197 | 5.938 | 8.962 | 7.818 | 1.000061 |
| Left shift 4096 B | 5.239 | 5.145 | 5.783 | 8.916 | 6.578 | 1.000061 |

<details>
<summary>Timing components and ranges (ms)</summary>

| Layout | DAG | Cap B | Repeats | Plan | Schedule | Record | GPU | GPU min–max | First total | Total | Total min–max |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Near-equal swap | Shared | 512 | 3 | 0.008 | 0.001 | 0.389 | 265.236 | 264.937–265.275 | 366.574 | 265.767 | 265.721–265.795 |
| Near-equal swap | Shared | 4,096 | 3 | 0.007 | 0.000 | 0.396 | 269.479 | 268.373–269.978 | 371.653 | 270.510 | 268.848–270.868 |
| Near-equal swap | Shared | 16,384 | 3 | 0.007 | 0.001 | 0.384 | 464.033 | 462.983–464.041 | 566.178 | 464.545 | 463.763–464.849 |
| Near-equal swap | Shared | Device | 3 | 0.008 | 0.001 | 0.394 | 709.794 | 709.664–709.991 | 809.044 | 710.299 | 710.169–710.520 |
| Near-equal swap | External | 4,096 | 3 | 0.007 | 0.002 | 0.397 | 53.838 | 53.799–53.993 | 165.054 | 54.539 | 54.341–54.662 |
| Near-equal swap, small | Shared | 512 | 3 | 0.002 | 0.000 | 0.296 | 0.427 | 0.427–0.439 | 101.654 | 0.784 | 0.767–0.794 |
| Near-equal swap, small | Shared | 4,096 | 3 | 0.002 | 0.000 | 0.306 | 0.445 | 0.439–0.509 | 102.062 | 0.828 | 0.786–0.858 |
| Near-equal swap, small | Shared | 16,384 | 3 | 0.002 | 0.000 | 0.298 | 0.904 | 0.904–0.906 | 103.522 | 1.245 | 1.237–1.266 |
| Near-equal swap, small | Shared | Device | 3 | 0.002 | 0.000 | 0.295 | 1.518 | 1.517–1.519 | 100.198 | 1.858 | 1.851–1.881 |
| Near-equal swap, small | External | 4,096 | 3 | 0.002 | 0.001 | 0.301 | 0.134 | 0.132–0.135 | 111.375 | 0.483 | 0.479–0.486 |
| Coprime rotation | Shared | 512 | 3 | 0.007 | 0.001 | 0.363 | 42.758 | 42.643–42.826 | 143.962 | 43.231 | 43.173–43.291 |
| Coprime rotation | Shared | 4,096 | 3 | 0.008 | 0.001 | 0.362 | 35.654 | 34.870–36.617 | 137.414 | 36.135 | 35.636–37.379 |
| Coprime rotation | Shared | 16,384 | 3 | 0.007 | 0.001 | 0.364 | 56.226 | 56.190–56.339 | 158.972 | 56.957 | 56.832–57.043 |
| Coprime rotation | Shared | Device | 3 | 0.007 | 0.001 | 0.364 | 86.783 | 86.759–86.923 | 185.951 | 87.418 | 87.276–87.521 |
| Coprime rotation | External | 4,096 | 3 | 0.007 | 0.002 | 0.356 | 7.474 | 7.466–7.478 | 117.567 | 7.882 | 7.862–7.889 |
| Three blocks | Shared | 512 | 3 | 0.010 | 0.001 | 0.445 | 254.817 | 254.036–255.669 | 359.709 | 255.596 | 254.895–256.260 |
| Three blocks | Shared | 4,096 | 3 | 0.009 | 0.001 | 0.441 | 249.674 | 245.381–264.204 | 365.984 | 250.207 | 245.911–264.731 |
| Three blocks | Shared | 16,384 | 3 | 0.009 | 0.001 | 0.442 | 260.459 | 259.838–260.790 | 361.091 | 261.001 | 260.713–261.644 |
| Three blocks | Shared | Device | 3 | 0.009 | 0.001 | 0.450 | 348.948 | 346.920–349.825 | 448.381 | 349.484 | 347.450–350.392 |
| Three blocks | External | 4,096 | 3 | 0.009 | 0.002 | 0.443 | 53.305 | 53.299–53.315 | 165.276 | 53.833 | 53.832–53.866 |
| Right shift 4096 B | Shared | 512 | 3 | 0.008 | 0.001 | 0.383 | 4.835 | 4.824–4.870 | 106.380 | 5.276 | 5.260–5.305 |
| Right shift 4096 B | Shared | 4,096 | 3 | 0.008 | 0.001 | 0.389 | 4.757 | 4.741–4.759 | 106.088 | 5.197 | 5.185–5.228 |
| Right shift 4096 B | Shared | 16,384 | 3 | 0.007 | 0.001 | 0.386 | 5.494 | 5.470–5.520 | 108.050 | 5.938 | 5.906–5.958 |
| Right shift 4096 B | Shared | Device | 3 | 0.007 | 0.001 | 0.401 | 8.494 | 8.446–8.548 | 107.489 | 8.962 | 8.876–9.001 |
| Right shift 4096 B | External | 4,096 | 3 | 0.007 | 0.002 | 0.401 | 7.357 | 7.355–7.361 | 118.426 | 7.818 | 7.817–7.821 |
| Left shift 4096 B | Shared | 512 | 3 | 0.007 | 0.001 | 0.382 | 4.783 | 4.777–4.806 | 108.171 | 5.239 | 5.220–5.241 |
| Left shift 4096 B | Shared | 4,096 | 3 | 0.007 | 0.001 | 0.392 | 4.695 | 4.689–4.706 | 106.247 | 5.145 | 5.141–5.145 |
| Left shift 4096 B | Shared | 16,384 | 3 | 0.007 | 0.001 | 0.398 | 5.331 | 5.320–5.339 | 107.047 | 5.783 | 5.774–5.827 |
| Left shift 4096 B | Shared | Device | 3 | 0.007 | 0.001 | 0.402 | 8.462 | 8.410–8.473 | 107.943 | 8.916 | 8.843–8.945 |
| Left shift 4096 B | External | 4,096 | 3 | 0.007 | 0.002 | 0.395 | 6.091 | 6.086–6.124 | 116.768 | 6.578 | 6.541–6.587 |

</details>

<details>
<summary>Boundary storage and logical writes</summary>

| Layout | DAG | Cap B | Shared B/group | Shared groups | Sum B | Peak external B | Managed writes B | External writes B | Dispatches | WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Near-equal swap | Shared | 512 | 512 | 1 | 512 | 0 | 134,217,732 | 0 | 1 | 1.000000 |
| Near-equal swap | Shared | 4,096 | 4,096 | 1 | 4,096 | 0 | 134,217,732 | 0 | 1 | 1.000000 |
| Near-equal swap | Shared | 16,384 | 16,384 | 1 | 16,384 | 0 | 134,217,732 | 0 | 1 | 1.000000 |
| Near-equal swap | Shared | Device | 49,152 | 1 | 49,152 | 0 | 134,217,732 | 0 | 1 | 1.000000 |
| Near-equal swap | External | 4,096 | 0 | — | 0 | 4,096 | 134,217,732 | 4,096 | 2 | 1.000031 |
| Near-equal swap, small | Shared | 512 | 512 | 1 | 512 | 0 | 262,148 | 0 | 1 | 1.000000 |
| Near-equal swap, small | Shared | 4,096 | 4,096 | 1 | 4,096 | 0 | 262,148 | 0 | 1 | 1.000000 |
| Near-equal swap, small | Shared | 16,384 | 16,384 | 1 | 16,384 | 0 | 262,148 | 0 | 1 | 1.000000 |
| Near-equal swap, small | Shared | Device | 49,152 | 1 | 49,152 | 0 | 262,148 | 0 | 1 | 1.000000 |
| Near-equal swap, small | External | 4,096 | 0 | — | 0 | 4,036 | 262,148 | 4,036 | 2 | 1.015396 |
| Coprime rotation | Shared | 512 | 512 | 1 | 512 | 0 | 16,777,212 | 0 | 1 | 1.000000 |
| Coprime rotation | Shared | 4,096 | 4,096 | 1 | 4,096 | 0 | 16,777,212 | 0 | 1 | 1.000000 |
| Coprime rotation | Shared | 16,384 | 16,384 | 1 | 16,384 | 0 | 16,777,212 | 0 | 1 | 1.000000 |
| Coprime rotation | Shared | Device | 49,152 | 1 | 49,152 | 0 | 16,777,212 | 0 | 1 | 1.000000 |
| Coprime rotation | External | 4,096 | 0 | — | 0 | 4,096 | 16,777,212 | 4,096 | 2 | 1.000244 |
| Three blocks | Shared | 512 | 512 | 2 | 1,024 | 0 | 123,033,016 | 0 | 1 | 1.000000 |
| Three blocks | Shared | 4,096 | 4,096 | 2 | 8,192 | 0 | 123,033,016 | 0 | 1 | 1.000000 |
| Three blocks | Shared | 16,384 | 16,384 | 2 | 32,768 | 0 | 123,033,016 | 0 | 1 | 1.000000 |
| Three blocks | Shared | Device | 49,152 | 2 | 98,304 | 0 | 123,033,016 | 0 | 1 | 1.000000 |
| Three blocks | External | 4,096 | 0 | — | 0 | 4,096 | 123,033,016 | 4,096 | 2 | 1.000033 |
| Right shift 4096 B | Shared | 512 | 512 | 1,024 | 524,288 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Right shift 4096 B | Shared | 4,096 | 4,096 | 1,024 | 4,194,304 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Right shift 4096 B | Shared | 16,384 | 16,384 | 1,024 | 16,777,216 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Right shift 4096 B | Shared | Device | 49,152 | 1,024 | 50,331,648 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Right shift 4096 B | External | 4,096 | 0 | — | 0 | 4,096 | 67,108,864 | 4,096 | 2 | 1.000061 |
| Left shift 4096 B | Shared | 512 | 512 | 1,024 | 524,288 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Left shift 4096 B | Shared | 4,096 | 4,096 | 1,024 | 4,194,304 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Left shift 4096 B | Shared | 16,384 | 16,384 | 1,024 | 16,777,216 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Left shift 4096 B | Shared | Device | 49,152 | 1,024 | 50,331,648 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Left shift 4096 B | External | 4,096 | 0 | — | 0 | 4,096 | 67,108,864 | 4,096 | 2 | 1.000061 |

</details>

### Intel(R) Arc(tm) A770 Graphics (DG2)

| Layout | 512 B | 4 KiB | 16 KiB | Device limit | External 4 KiB | External WA |
| --- | --- | --- | --- | --- | --- | --- |
| Near-equal swap | 1,423.789 | 1,418.518 | 1,449.485 | 3,022.645 | 180.086 | 1.000031 |
| Near-equal swap, small | 4.154 | 4.307 | 5.711 | 11.796 | 1.324 | 1.015396 |
| Coprime rotation | 372.733 | 202.833 | 187.959 | 381.878 | 45.295 | 1.000244 |
| Three blocks | 1,469.952 | 1,218.389 | 1,143.542 | 1,481.268 | 322.063 | 1.000033 |
| Right shift 4096 B | 6.595 | 12.446 | 41.258 | 348.824 | 22.461 | 1.000061 |
| Left shift 4096 B | 6.642 | 12.811 | 41.083 | 345.255 | 15.479 | 1.000061 |

<details>
<summary>Timing components and ranges (ms)</summary>

| Layout | DAG | Cap B | Repeats | Plan | Schedule | Record | GPU | GPU min–max | First total | Total | Total min–max |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Near-equal swap | Shared | 512 | 3 | 0.008 | 0.002 | 0.100 | 1,423.056 | 1,419.324–1,423.987 | 1,437.469 | 1,423.789 | 1,420.179–1,424.982 |
| Near-equal swap | Shared | 4,096 | 3 | 0.008 | 0.002 | 0.088 | 1,418.062 | 1,418.025–1,418.070 | 3,675.682 | 1,418.518 | 1,418.342–1,418.799 |
| Near-equal swap | Shared | 16,384 | 3 | 0.008 | 0.002 | 0.098 | 1,448.757 | 1,447.521–1,452.818 | 3,714.424 | 1,449.485 | 1,448.059–1,453.185 |
| Near-equal swap | Shared | Device | 3 | 0.008 | 0.002 | 0.092 | 3,021.987 | 3,021.251–3,030.828 | 3,026.473 | 3,022.645 | 3,021.537–3,031.083 |
| Near-equal swap | External | 4,096 | 3 | 0.008 | 0.002 | 0.091 | 179.228 | 173.135–181.435 | 193.296 | 180.086 | 174.103–182.283 |
| Near-equal swap, small | Shared | 512 | 3 | 0.003 | 0.001 | 0.035 | 3.918 | 3.891–3.955 | 5.604 | 4.154 | 4.111–4.177 |
| Near-equal swap, small | Shared | 4,096 | 3 | 0.002 | 0.001 | 0.035 | 4.092 | 3.855–4.164 | 5.573 | 4.307 | 4.096–4.389 |
| Near-equal swap, small | Shared | 16,384 | 3 | 0.002 | 0.001 | 0.034 | 5.483 | 5.449–5.512 | 7.101 | 5.711 | 5.683–5.730 |
| Near-equal swap, small | Shared | Device | 3 | 0.003 | 0.001 | 0.042 | 11.528 | 10.969–12.083 | 13.694 | 11.796 | 11.208–12.342 |
| Near-equal swap, small | External | 4,096 | 3 | 0.002 | 0.001 | 0.034 | 1.096 | 1.092–1.113 | 2.521 | 1.324 | 1.313–1.337 |
| Coprime rotation | Shared | 512 | 3 | 0.007 | 0.002 | 0.075 | 372.058 | 371.887–372.059 | 376.335 | 372.733 | 372.627–372.738 |
| Coprime rotation | Shared | 4,096 | 3 | 0.007 | 0.002 | 0.076 | 201.970 | 201.967–202.074 | 209.916 | 202.833 | 202.735–202.947 |
| Coprime rotation | Shared | 16,384 | 3 | 0.008 | 0.002 | 0.076 | 187.269 | 187.103–187.274 | 196.991 | 187.959 | 187.933–187.960 |
| Coprime rotation | Shared | Device | 3 | 0.007 | 0.002 | 0.075 | 381.144 | 380.861–381.877 | 384.981 | 381.878 | 381.317–382.344 |
| Coprime rotation | External | 4,096 | 3 | 0.008 | 0.002 | 0.071 | 44.475 | 44.474–44.476 | 54.067 | 45.295 | 44.988–45.301 |
| Three blocks | Shared | 512 | 3 | 0.009 | 0.002 | 0.099 | 1,469.254 | 1,468.695–1,471.293 | 1,472.829 | 1,469.952 | 1,469.386–1,471.918 |
| Three blocks | Shared | 4,096 | 3 | 0.008 | 0.002 | 0.093 | 1,217.725 | 1,216.821–1,218.990 | 1,232.237 | 1,218.389 | 1,217.514–1,219.705 |
| Three blocks | Shared | 16,384 | 3 | 0.008 | 0.002 | 0.093 | 1,142.798 | 1,142.788–1,146.941 | 1,145.228 | 1,143.542 | 1,143.527–1,147.628 |
| Three blocks | Shared | Device | 3 | 0.008 | 0.002 | 0.096 | 1,480.834 | 1,480.771–1,481.911 | 1,492.485 | 1,481.268 | 1,481.216–1,482.282 |
| Three blocks | External | 4,096 | 3 | 0.009 | 0.002 | 0.090 | 321.220 | 321.200–326.094 | 344.323 | 322.063 | 321.992–326.980 |
| Right shift 4096 B | Shared | 512 | 3 | 0.007 | 0.002 | 0.085 | 6.101 | 5.973–6.348 | 8.515 | 6.595 | 6.543–6.864 |
| Right shift 4096 B | Shared | 4,096 | 3 | 0.007 | 0.002 | 0.093 | 11.990 | 11.064–12.396 | 2,246.119 | 12.446 | 11.517–13.197 |
| Right shift 4096 B | Shared | 16,384 | 3 | 0.007 | 0.002 | 0.087 | 40.690 | 40.458–40.725 | 2,330.659 | 41.258 | 41.244–41.510 |
| Right shift 4096 B | Shared | Device | 3 | 0.007 | 0.002 | 0.085 | 348.185 | 347.945–348.675 | 2,608.228 | 348.824 | 348.772–349.045 |
| Right shift 4096 B | External | 4,096 | 3 | 0.007 | 0.002 | 0.093 | 21.972 | 18.930–23.598 | 22.934 | 22.461 | 19.518–24.086 |
| Left shift 4096 B | Shared | 512 | 3 | 0.007 | 0.002 | 0.099 | 6.115 | 5.183–6.168 | 7.312 | 6.642 | 5.688–6.738 |
| Left shift 4096 B | Shared | 4,096 | 3 | 0.007 | 0.002 | 0.094 | 12.223 | 12.155–12.700 | 12.951 | 12.811 | 12.622–13.179 |
| Left shift 4096 B | Shared | 16,384 | 3 | 0.007 | 0.002 | 0.087 | 40.456 | 40.385–40.472 | 70.428 | 41.083 | 41.032–41.200 |
| Left shift 4096 B | Shared | Device | 3 | 0.007 | 0.002 | 0.087 | 344.443 | 344.296–346.205 | 372.727 | 345.255 | 344.835–347.020 |
| Left shift 4096 B | External | 4,096 | 3 | 0.007 | 0.001 | 0.087 | 14.996 | 14.994–15.793 | 15.078 | 15.479 | 15.452–16.258 |

</details>

<details>
<summary>Boundary storage and logical writes</summary>

| Layout | DAG | Cap B | Shared B/group | Shared groups | Sum B | Peak external B | Managed writes B | External writes B | Dispatches | WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Near-equal swap | Shared | 512 | 512 | 1 | 512 | 0 | 134,217,732 | 0 | 1 | 1.000000 |
| Near-equal swap | Shared | 4,096 | 4,096 | 1 | 4,096 | 0 | 134,217,732 | 0 | 1 | 1.000000 |
| Near-equal swap | Shared | 16,384 | 16,384 | 1 | 16,384 | 0 | 134,217,732 | 0 | 1 | 1.000000 |
| Near-equal swap | Shared | Device | 49,152 | 1 | 49,152 | 0 | 134,217,732 | 0 | 1 | 1.000000 |
| Near-equal swap | External | 4,096 | 0 | — | 0 | 4,096 | 134,217,732 | 4,096 | 2 | 1.000031 |
| Near-equal swap, small | Shared | 512 | 512 | 1 | 512 | 0 | 262,148 | 0 | 1 | 1.000000 |
| Near-equal swap, small | Shared | 4,096 | 4,096 | 1 | 4,096 | 0 | 262,148 | 0 | 1 | 1.000000 |
| Near-equal swap, small | Shared | 16,384 | 16,384 | 1 | 16,384 | 0 | 262,148 | 0 | 1 | 1.000000 |
| Near-equal swap, small | Shared | Device | 49,152 | 1 | 49,152 | 0 | 262,148 | 0 | 1 | 1.000000 |
| Near-equal swap, small | External | 4,096 | 0 | — | 0 | 4,036 | 262,148 | 4,036 | 2 | 1.015396 |
| Coprime rotation | Shared | 512 | 512 | 1 | 512 | 0 | 16,777,212 | 0 | 1 | 1.000000 |
| Coprime rotation | Shared | 4,096 | 4,096 | 1 | 4,096 | 0 | 16,777,212 | 0 | 1 | 1.000000 |
| Coprime rotation | Shared | 16,384 | 16,384 | 1 | 16,384 | 0 | 16,777,212 | 0 | 1 | 1.000000 |
| Coprime rotation | Shared | Device | 49,152 | 1 | 49,152 | 0 | 16,777,212 | 0 | 1 | 1.000000 |
| Coprime rotation | External | 4,096 | 0 | — | 0 | 4,096 | 16,777,212 | 4,096 | 2 | 1.000244 |
| Three blocks | Shared | 512 | 512 | 2 | 1,024 | 0 | 123,033,016 | 0 | 1 | 1.000000 |
| Three blocks | Shared | 4,096 | 4,096 | 2 | 8,192 | 0 | 123,033,016 | 0 | 1 | 1.000000 |
| Three blocks | Shared | 16,384 | 16,384 | 2 | 32,768 | 0 | 123,033,016 | 0 | 1 | 1.000000 |
| Three blocks | Shared | Device | 49,152 | 2 | 98,304 | 0 | 123,033,016 | 0 | 1 | 1.000000 |
| Three blocks | External | 4,096 | 0 | — | 0 | 4,096 | 123,033,016 | 4,096 | 2 | 1.000033 |
| Right shift 4096 B | Shared | 512 | 512 | 1,024 | 524,288 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Right shift 4096 B | Shared | 4,096 | 4,096 | 1,024 | 4,194,304 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Right shift 4096 B | Shared | 16,384 | 16,384 | 1,024 | 16,777,216 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Right shift 4096 B | Shared | Device | 49,152 | 1,024 | 50,331,648 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Right shift 4096 B | External | 4,096 | 0 | — | 0 | 4,096 | 67,108,864 | 4,096 | 2 | 1.000061 |
| Left shift 4096 B | Shared | 512 | 512 | 1,024 | 524,288 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Left shift 4096 B | Shared | 4,096 | 4,096 | 1,024 | 4,194,304 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Left shift 4096 B | Shared | 16,384 | 16,384 | 1,024 | 16,777,216 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Left shift 4096 B | Shared | Device | 49,152 | 1,024 | 50,331,648 | 0 | 67,108,864 | 0 | 1 | 1.000000 |
| Left shift 4096 B | External | 4,096 | 0 | — | 0 | 4,096 | 67,108,864 | 4,096 | 2 | 1.000061 |

</details>

<!-- shared:end -->

## Hybrid DAG

The [hybrid schedule](vulkan/README.md#hybrid-dag-comparison) first saves boundaries between workgroups in external scratch. Each group then stages its own cuts in shared memory. Each shared or hybrid workgroup has up to 512 B for boundary values. The movement shader uses the same lane counts as the shared-only sweep. The external-only DAG uses one lane per outer segment. In the hybrid columns the heading gives the **external grant for the entire operation**.

The tables compare median total milliseconds from planning to fence completion. These runs use fresh measurements for both controls, one first trial and five repetitions per profile, randomized profile order and a separate process per profile. The external and hybrid profiles allow WA up to 2.000. Total WA includes external saves and excludes workgroup-local accesses. Each profile writes every managed destination once. Effective payload GB/s divides moved bytes by the median GPU timestamp interval, including both dispatches when external boundaries are needed. It counts each moved byte once. Hardware memory traffic and bandwidth utilization were not measured.

Near-equal swap has one cycle. The external-only control gives 1,024 segments to eight workgroups. At 32 B the hybrid also uses eight movement workgroups, with eight outer segments and 128 inner segments each. Their timings are close on the RTX. A 512 B external grant gives 128 movement groups and 16,384 inner segments at WA 1.000003815. This brings the total down to 20.455 ms on the RTX and 113.311 ms on the Arc. The fastest measured grant for this layout was 4 KiB on both devices.

Each shift starts with 1,024 independent paths of equal length. Splitting them all once costs 4,096 B. Smaller hybrid grants select the shared-only route and have zero external writes. The expanded tables show the actual route and workgroup counts for each trial condition.

<!-- hybrid:start -->

### NVIDIA GeForce RTX 5060 Ti — hybrid comparison

| Layout | External 4 KiB | Shared only | Hybrid 32 B | Hybrid 128 B | Hybrid 512 B | Hybrid 2048 B | Hybrid 4096 B |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Near-equal swap | 54.820 | 266.627 | 54.892 | 25.730 | 20.455 | 20.558 | 19.458 |
| Near-equal swap, small | 0.484 | 0.768 | 0.466 | 0.401 | 0.390 | 0.394 | 0.410 |
| Coprime rotation | 7.839 | 43.460 | 7.820 | 2.586 | 2.167 | 2.111 | 2.010 |
| Three blocks | 53.920 | 255.642 | 53.045 | 27.299 | 23.156 | 24.140 | 21.266 |
| Right shift 4096 B | 7.801 | 5.280 | 5.312 | 5.365 | 5.277 | 5.292 | 5.482 |
| Left shift 4096 B | 6.541 | 5.280 | 5.257 | 5.271 | 5.277 | 5.264 | 5.016 |

<details>
<summary>Timings (ms) and effective payload rate</summary>

| Layout | Profile | Repeats | First total | Total | Total min–max | GPU | GPU min–max | GB/s |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Near-equal swap | dag | 5 | 165.242 | 54.820 | 54.238–54.930 | 54.078 | 53.785–54.398 | 2.48 |
| Near-equal swap | shared | 5 | 373.713 | 266.627 | 265.390–269.292 | 265.768 | 264.867–268.475 | 0.51 |
| Near-equal swap | hybrid 32 B | 5 | 262.697 | 54.892 | 54.307–55.371 | 54.110 | 53.779–54.757 | 2.48 |
| Near-equal swap | hybrid 128 B | 5 | 233.889 | 25.730 | 25.618–26.192 | 25.229 | 25.148–25.319 | 5.32 |
| Near-equal swap | hybrid 512 B | 5 | 227.676 | 20.455 | 20.374–20.477 | 19.979 | 19.927–19.996 | 6.72 |
| Near-equal swap | hybrid 2048 B | 5 | 228.304 | 20.558 | 20.508–20.573 | 20.075 | 20.054–20.095 | 6.69 |
| Near-equal swap | hybrid 4096 B | 5 | 227.915 | 19.458 | 19.449–19.508 | 18.999 | 18.962–19.020 | 7.06 |
| Near-equal swap, small | dag | 5 | 110.426 | 0.484 | 0.382–0.499 | 0.133 | 0.132–0.134 | 1.97 |
| Near-equal swap, small | shared | 5 | 107.061 | 0.768 | 0.757–0.787 | 0.429 | 0.427–0.431 | 0.61 |
| Near-equal swap, small | hybrid 32 B | 5 | 207.551 | 0.466 | 0.453–0.475 | 0.108 | 0.107–0.118 | 2.43 |
| Near-equal swap, small | hybrid 128 B | 5 | 207.063 | 0.401 | 0.390–0.405 | 0.048 | 0.048–0.048 | 5.45 |
| Near-equal swap, small | hybrid 512 B | 5 | 208.168 | 0.390 | 0.385–0.397 | 0.040 | 0.040–0.041 | 6.51 |
| Near-equal swap, small | hybrid 2048 B | 5 | 208.408 | 0.394 | 0.389–0.410 | 0.052 | 0.052–0.053 | 5.02 |
| Near-equal swap, small | hybrid 4096 B | 5 | 207.320 | 0.410 | 0.366–0.421 | 0.060 | 0.060–0.061 | 4.35 |
| Coprime rotation | dag | 5 | 118.026 | 7.839 | 7.828–7.891 | 7.471 | 7.464–7.487 | 2.25 |
| Coprime rotation | shared | 5 | 149.637 | 43.460 | 43.374–43.665 | 43.000 | 42.930–43.234 | 0.39 |
| Coprime rotation | hybrid 32 B | 5 | 214.712 | 7.820 | 7.794–7.844 | 7.440 | 7.434–7.449 | 2.25 |
| Coprime rotation | hybrid 128 B | 5 | 209.704 | 2.586 | 2.551–2.606 | 2.206 | 2.182–2.221 | 7.61 |
| Coprime rotation | hybrid 512 B | 5 | 210.567 | 2.167 | 2.152–2.204 | 1.789 | 1.779–1.798 | 9.38 |
| Coprime rotation | hybrid 2048 B | 5 | 209.589 | 2.111 | 2.089–2.150 | 1.735 | 1.720–1.737 | 9.67 |
| Coprime rotation | hybrid 4096 B | 5 | 209.607 | 2.010 | 1.979–2.047 | 1.630 | 1.627–1.632 | 10.30 |
| Three blocks | dag | 5 | 165.963 | 53.920 | 53.847–54.307 | 53.358 | 53.259–53.443 | 2.31 |
| Three blocks | shared | 5 | 363.557 | 255.642 | 254.216–260.609 | 255.062 | 253.627–259.753 | 0.48 |
| Three blocks | hybrid 32 B | 5 | 263.474 | 53.045 | 52.912–53.329 | 52.401 | 52.326–52.459 | 2.35 |
| Three blocks | hybrid 128 B | 5 | 237.550 | 27.299 | 26.910–27.397 | 26.493 | 26.401–26.517 | 4.64 |
| Three blocks | hybrid 512 B | 5 | 234.167 | 23.156 | 23.112–23.165 | 22.637 | 22.606–22.659 | 5.44 |
| Three blocks | hybrid 2048 B | 5 | 233.653 | 24.140 | 24.012–24.400 | 23.616 | 23.492–23.754 | 5.21 |
| Three blocks | hybrid 4096 B | 5 | 232.822 | 21.266 | 21.225–21.346 | 20.726 | 20.717–20.775 | 5.94 |
| Right shift 4096 B | dag | 5 | 118.856 | 7.801 | 7.794–7.826 | 7.353 | 7.344–7.363 | 9.13 |
| Right shift 4096 B | shared | 5 | 112.984 | 5.280 | 5.250–5.290 | 4.835 | 4.795–4.845 | 13.88 |
| Right shift 4096 B | hybrid 32 B | 5 | 112.828 | 5.312 | 5.264–5.324 | 4.855 | 4.821–4.863 | 13.82 |
| Right shift 4096 B | hybrid 128 B | 5 | 113.549 | 5.365 | 5.238–6.110 | 4.858 | 4.798–4.874 | 13.82 |
| Right shift 4096 B | hybrid 512 B | 5 | 113.723 | 5.277 | 5.225–5.318 | 4.843 | 4.790–4.854 | 13.86 |
| Right shift 4096 B | hybrid 2048 B | 5 | 113.121 | 5.292 | 5.249–5.321 | 4.842 | 4.809–4.878 | 13.86 |
| Right shift 4096 B | hybrid 4096 B | 5 | 215.032 | 5.482 | 5.442–5.508 | 5.029 | 5.001–5.042 | 13.34 |
| Left shift 4096 B | dag | 5 | 118.660 | 6.541 | 6.534–6.648 | 6.098 | 6.090–6.114 | 11.01 |
| Left shift 4096 B | shared | 5 | 113.480 | 5.280 | 5.206–5.286 | 4.830 | 4.775–4.840 | 13.89 |
| Left shift 4096 B | hybrid 32 B | 5 | 113.453 | 5.257 | 5.251–5.294 | 4.812 | 4.804–4.843 | 13.95 |
| Left shift 4096 B | hybrid 128 B | 5 | 112.848 | 5.271 | 5.250–5.274 | 4.820 | 4.818–4.824 | 13.92 |
| Left shift 4096 B | hybrid 512 B | 5 | 113.785 | 5.277 | 5.235–5.332 | 4.829 | 4.792–4.833 | 13.90 |
| Left shift 4096 B | hybrid 2048 B | 5 | 113.441 | 5.264 | 5.208–5.269 | 4.806 | 4.762–4.829 | 13.96 |
| Left shift 4096 B | hybrid 4096 B | 5 | 218.480 | 5.016 | 4.994–5.143 | 4.542 | 4.518–4.572 | 14.78 |

</details>

<details>
<summary>Workgroups and writes</summary>

| Layout | Profile | Route | Save WGs | Move WGs | Shared B/WG | External peak B | External writes B | WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Near-equal swap | dag | dag | 8 | 8 | 0 | 4,096 | 4,096 | 1.000030518 |
| Near-equal swap | shared | shared | 0 | 1 | 512 | 0 | 0 | 1.000000000 |
| Near-equal swap | hybrid 32 B | hybrid | 1 | 8 | 512 | 32 | 32 | 1.000000238 |
| Near-equal swap | hybrid 128 B | hybrid | 1 | 32 | 512 | 128 | 128 | 1.000000954 |
| Near-equal swap | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000003815 |
| Near-equal swap | hybrid 2048 B | hybrid | 4 | 512 | 512 | 2,048 | 2,048 | 1.000015259 |
| Near-equal swap | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000030518 |
| Near-equal swap, small | dag | dag | 8 | 8 | 0 | 4,036 | 4,036 | 1.015395883 |
| Near-equal swap, small | shared | shared | 0 | 1 | 512 | 0 | 0 | 1.000000000 |
| Near-equal swap, small | hybrid 32 B | hybrid | 1 | 8 | 512 | 32 | 32 | 1.000122068 |
| Near-equal swap, small | hybrid 128 B | hybrid | 1 | 32 | 512 | 128 | 128 | 1.000488274 |
| Near-equal swap, small | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.001953095 |
| Near-equal swap, small | hybrid 2048 B | hybrid | 4 | 509 | 512 | 2,036 | 2,036 | 1.007766605 |
| Near-equal swap, small | hybrid 4096 B | hybrid | 8 | 1009 | 260 | 4,036 | 4,036 | 1.015395883 |
| Coprime rotation | dag | dag | 8 | 8 | 0 | 4,096 | 4,096 | 1.000244141 |
| Coprime rotation | shared | shared | 0 | 1 | 512 | 0 | 0 | 1.000000000 |
| Coprime rotation | hybrid 32 B | hybrid | 1 | 8 | 512 | 32 | 32 | 1.000001907 |
| Coprime rotation | hybrid 128 B | hybrid | 1 | 32 | 512 | 128 | 128 | 1.000007629 |
| Coprime rotation | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000030518 |
| Coprime rotation | hybrid 2048 B | hybrid | 4 | 512 | 512 | 2,048 | 2,048 | 1.000122070 |
| Coprime rotation | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000244141 |
| Three blocks | dag | dag | 8 | 8 | 0 | 4,096 | 4,096 | 1.000033292 |
| Three blocks | shared | shared | 0 | 2 | 512 | 0 | 0 | 1.000000000 |
| Three blocks | hybrid 32 B | hybrid | 1 | 8 | 512 | 32 | 32 | 1.000000260 |
| Three blocks | hybrid 128 B | hybrid | 1 | 32 | 512 | 128 | 128 | 1.000001040 |
| Three blocks | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000004161 |
| Three blocks | hybrid 2048 B | hybrid | 4 | 512 | 512 | 2,048 | 2,048 | 1.000016646 |
| Three blocks | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000033292 |
| Right shift 4096 B | dag | dag | 16 | 16 | 0 | 4,096 | 4,096 | 1.000061035 |
| Right shift 4096 B | shared | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Right shift 4096 B | hybrid 32 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Right shift 4096 B | hybrid 128 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Right shift 4096 B | hybrid 512 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Right shift 4096 B | hybrid 2048 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Right shift 4096 B | hybrid 4096 B | hybrid | 16 | 2048 | 512 | 4,096 | 4,096 | 1.000061035 |
| Left shift 4096 B | dag | dag | 16 | 16 | 0 | 4,096 | 4,096 | 1.000061035 |
| Left shift 4096 B | shared | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Left shift 4096 B | hybrid 32 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Left shift 4096 B | hybrid 128 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Left shift 4096 B | hybrid 512 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Left shift 4096 B | hybrid 2048 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Left shift 4096 B | hybrid 4096 B | hybrid | 16 | 2048 | 512 | 4,096 | 4,096 | 1.000061035 |

</details>

### Intel(R) Arc(tm) A770 Graphics (DG2) — hybrid comparison

| Layout | External 4 KiB | Shared only | Hybrid 32 B | Hybrid 128 B | Hybrid 512 B | Hybrid 2048 B | Hybrid 4096 B |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Near-equal swap | 173.917 | 1,424.905 | 178.962 | 52.448 | 113.311 | 40.183 | 32.451 |
| Near-equal swap, small | 2.471 | 7.811 | 1.332 | 1.252 | 2.201 | 1.581 | 1.106 |
| Coprime rotation | 45.171 | 372.504 | 47.600 | 15.444 | 25.563 | 4.915 | 3.775 |
| Three blocks | 322.101 | 1,474.958 | 343.511 | 80.931 | 159.018 | 49.409 | 39.345 |
| Right shift 4096 B | 23.438 | 6.672 | 6.631 | 6.698 | 6.825 | 6.215 | 9.519 |
| Left shift 4096 B | 25.388 | 6.555 | 6.571 | 6.576 | 6.472 | 6.638 | 9.407 |

<details>
<summary>Timings (ms) and effective payload rate</summary>

| Layout | Profile | Repeats | First total | Total | Total min–max | GPU | GPU min–max | GB/s |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Near-equal swap | dag | 5 | 194.493 | 173.917 | 173.666–181.527 | 173.137 | 173.131–180.703 | 0.78 |
| Near-equal swap | shared | 5 | 1,447.768 | 1,424.905 | 1,423.953–1,425.348 | 1,424.234 | 1,423.304–1,424.863 | 0.09 |
| Near-equal swap | hybrid 32 B | 5 | 200.819 | 178.962 | 178.594–184.898 | 178.109 | 177.928–184.096 | 0.75 |
| Near-equal swap | hybrid 128 B | 5 | 54.887 | 52.448 | 45.628–55.687 | 51.661 | 44.819–55.072 | 2.60 |
| Near-equal swap | hybrid 512 B | 5 | 107.740 | 113.311 | 92.657–113.693 | 112.716 | 91.775–112.762 | 1.19 |
| Near-equal swap | hybrid 2048 B | 5 | 37.744 | 40.183 | 33.588–42.385 | 39.325 | 33.062–41.528 | 3.41 |
| Near-equal swap | hybrid 4096 B | 5 | 29.848 | 32.451 | 28.192–35.365 | 31.885 | 26.518–34.438 | 4.21 |
| Near-equal swap, small | dag | 5 | 3.910 | 2.471 | 2.454–2.539 | 2.175 | 2.110–2.231 | 0.12 |
| Near-equal swap, small | shared | 5 | 10.411 | 7.811 | 5.378–10.170 | 7.457 | 5.082–9.431 | 0.04 |
| Near-equal swap, small | hybrid 32 B | 5 | 3.647 | 1.332 | 1.323–1.337 | 1.088 | 1.086–1.091 | 0.24 |
| Near-equal swap, small | hybrid 128 B | 5 | 3.745 | 1.252 | 1.073–1.285 | 0.934 | 0.778–0.965 | 0.28 |
| Near-equal swap, small | hybrid 512 B | 5 | 4.472 | 2.201 | 2.113–2.400 | 1.895 | 1.821–2.103 | 0.14 |
| Near-equal swap, small | hybrid 2048 B | 5 | 3.844 | 1.581 | 1.548–1.608 | 1.300 | 1.274–1.329 | 0.20 |
| Near-equal swap, small | hybrid 4096 B | 5 | 2,251.118 | 1.106 | 1.081–1.109 | 0.809 | 0.802–0.826 | 0.32 |
| Coprime rotation | dag | 5 | 71.667 | 45.171 | 44.976–45.327 | 44.475 | 44.471–44.477 | 0.38 |
| Coprime rotation | shared | 5 | 391.632 | 372.504 | 372.477–372.568 | 371.734 | 371.725–371.787 | 0.05 |
| Coprime rotation | hybrid 32 B | 5 | 59.093 | 47.600 | 47.218–47.833 | 46.722 | 46.720–46.756 | 0.36 |
| Coprime rotation | hybrid 128 B | 5 | 17.954 | 15.444 | 15.385–15.797 | 14.996 | 14.992–15.396 | 1.12 |
| Coprime rotation | hybrid 512 B | 5 | 39.428 | 25.563 | 25.254–32.239 | 25.045 | 24.816–31.395 | 0.67 |
| Coprime rotation | hybrid 2048 B | 5 | 7.658 | 4.915 | 4.901–4.958 | 4.535 | 4.532–4.537 | 3.70 |
| Coprime rotation | hybrid 4096 B | 5 | 6.253 | 3.775 | 3.757–3.866 | 3.392 | 3.381–3.485 | 4.95 |
| Three blocks | dag | 5 | 332.663 | 322.101 | 321.641–330.006 | 321.197 | 321.119–329.171 | 0.38 |
| Three blocks | shared | 5 | 1,489.530 | 1,474.958 | 1,469.730–1,474.991 | 1,474.186 | 1,469.075–1,474.291 | 0.08 |
| Three blocks | hybrid 32 B | 5 | 362.523 | 343.511 | 338.481–346.123 | 342.662 | 337.883–345.656 | 0.36 |
| Three blocks | hybrid 128 B | 5 | 81.056 | 80.931 | 73.141–81.998 | 80.361 | 72.595–81.373 | 1.53 |
| Three blocks | hybrid 512 B | 5 | 174.104 | 159.018 | 149.938–160.025 | 158.163 | 149.343–159.225 | 0.78 |
| Three blocks | hybrid 2048 B | 5 | 63.351 | 49.409 | 39.762–50.665 | 48.896 | 39.018–50.136 | 2.52 |
| Three blocks | hybrid 4096 B | 5 | 33.842 | 39.345 | 31.018–44.233 | 38.531 | 30.458–43.356 | 3.19 |
| Right shift 4096 B | dag | 5 | 30.810 | 23.438 | 20.833–26.698 | 22.935 | 20.335–26.100 | 2.93 |
| Right shift 4096 B | shared | 5 | 8.632 | 6.672 | 6.541–6.823 | 6.174 | 6.029–6.295 | 10.87 |
| Right shift 4096 B | hybrid 32 B | 5 | 8.560 | 6.631 | 6.505–6.709 | 6.126 | 6.008–6.232 | 10.95 |
| Right shift 4096 B | hybrid 128 B | 5 | 8.835 | 6.698 | 6.500–6.792 | 6.172 | 6.017–6.263 | 10.87 |
| Right shift 4096 B | hybrid 512 B | 5 | 8.683 | 6.825 | 6.709–7.052 | 6.300 | 6.188–6.527 | 10.65 |
| Right shift 4096 B | hybrid 2048 B | 5 | 7.944 | 6.215 | 4.573–6.802 | 5.702 | 4.014–6.309 | 11.77 |
| Right shift 4096 B | hybrid 4096 B | 5 | 11.964 | 9.519 | 9.292–9.727 | 8.970 | 8.749–9.197 | 7.48 |
| Left shift 4096 B | dag | 5 | 30.833 | 25.388 | 22.397–25.568 | 24.938 | 21.932–25.011 | 2.69 |
| Left shift 4096 B | shared | 5 | 8.363 | 6.555 | 6.511–6.643 | 6.064 | 5.921–6.164 | 11.07 |
| Left shift 4096 B | hybrid 32 B | 5 | 8.639 | 6.571 | 6.471–6.707 | 6.071 | 5.967–6.214 | 11.05 |
| Left shift 4096 B | hybrid 128 B | 5 | 8.454 | 6.576 | 6.453–6.737 | 6.076 | 5.956–6.227 | 11.05 |
| Left shift 4096 B | hybrid 512 B | 5 | 8.343 | 6.472 | 6.437–6.537 | 5.955 | 5.943–6.035 | 11.27 |
| Left shift 4096 B | hybrid 2048 B | 5 | 8.718 | 6.638 | 6.365–6.752 | 6.135 | 5.902–6.210 | 10.94 |
| Left shift 4096 B | hybrid 4096 B | 5 | 12.091 | 9.407 | 9.394–9.500 | 8.912 | 8.878–8.992 | 7.53 |

</details>

<details>
<summary>Workgroups and writes</summary>

| Layout | Profile | Route | Save WGs | Move WGs | Shared B/WG | External peak B | External writes B | WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Near-equal swap | dag | dag | 8 | 8 | 0 | 4,096 | 4,096 | 1.000030518 |
| Near-equal swap | shared | shared | 0 | 1 | 512 | 0 | 0 | 1.000000000 |
| Near-equal swap | hybrid 32 B | hybrid | 1 | 8 | 512 | 32 | 32 | 1.000000238 |
| Near-equal swap | hybrid 128 B | hybrid | 1 | 32 | 512 | 128 | 128 | 1.000000954 |
| Near-equal swap | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000003815 |
| Near-equal swap | hybrid 2048 B | hybrid | 4 | 512 | 512 | 2,048 | 2,048 | 1.000015259 |
| Near-equal swap | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000030518 |
| Near-equal swap, small | dag | dag | 8 | 8 | 0 | 4,036 | 4,036 | 1.015395883 |
| Near-equal swap, small | shared | shared | 0 | 1 | 512 | 0 | 0 | 1.000000000 |
| Near-equal swap, small | hybrid 32 B | hybrid | 1 | 8 | 512 | 32 | 32 | 1.000122068 |
| Near-equal swap, small | hybrid 128 B | hybrid | 1 | 32 | 512 | 128 | 128 | 1.000488274 |
| Near-equal swap, small | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.001953095 |
| Near-equal swap, small | hybrid 2048 B | hybrid | 4 | 509 | 512 | 2,036 | 2,036 | 1.007766605 |
| Near-equal swap, small | hybrid 4096 B | hybrid | 8 | 1009 | 260 | 4,036 | 4,036 | 1.015395883 |
| Coprime rotation | dag | dag | 8 | 8 | 0 | 4,096 | 4,096 | 1.000244141 |
| Coprime rotation | shared | shared | 0 | 1 | 512 | 0 | 0 | 1.000000000 |
| Coprime rotation | hybrid 32 B | hybrid | 1 | 8 | 512 | 32 | 32 | 1.000001907 |
| Coprime rotation | hybrid 128 B | hybrid | 1 | 32 | 512 | 128 | 128 | 1.000007629 |
| Coprime rotation | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000030518 |
| Coprime rotation | hybrid 2048 B | hybrid | 4 | 512 | 512 | 2,048 | 2,048 | 1.000122070 |
| Coprime rotation | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000244141 |
| Three blocks | dag | dag | 8 | 8 | 0 | 4,096 | 4,096 | 1.000033292 |
| Three blocks | shared | shared | 0 | 2 | 512 | 0 | 0 | 1.000000000 |
| Three blocks | hybrid 32 B | hybrid | 1 | 8 | 512 | 32 | 32 | 1.000000260 |
| Three blocks | hybrid 128 B | hybrid | 1 | 32 | 512 | 128 | 128 | 1.000001040 |
| Three blocks | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000004161 |
| Three blocks | hybrid 2048 B | hybrid | 4 | 512 | 512 | 2,048 | 2,048 | 1.000016646 |
| Three blocks | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000033292 |
| Right shift 4096 B | dag | dag | 16 | 16 | 0 | 4,096 | 4,096 | 1.000061035 |
| Right shift 4096 B | shared | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Right shift 4096 B | hybrid 32 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Right shift 4096 B | hybrid 128 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Right shift 4096 B | hybrid 512 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Right shift 4096 B | hybrid 2048 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Right shift 4096 B | hybrid 4096 B | hybrid | 16 | 2048 | 512 | 4,096 | 4,096 | 1.000061035 |
| Left shift 4096 B | dag | dag | 16 | 16 | 0 | 4,096 | 4,096 | 1.000061035 |
| Left shift 4096 B | shared | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Left shift 4096 B | hybrid 32 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Left shift 4096 B | hybrid 128 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Left shift 4096 B | hybrid 512 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Left shift 4096 B | hybrid 2048 B | shared | 0 | 1024 | 512 | 0 | 0 | 1.000000000 |
| Left shift 4096 B | hybrid 4096 B | hybrid | 16 | 2048 | 512 | 4,096 | 4,096 | 1.000061035 |

</details>

<!-- hybrid:end -->

## Additional shared and hybrid layouts

The extended suite covers the remaining main layouts. Each synthetic layout uses a shared-only run and two hybrid grants, 512 B and 4 KiB external, with up to 512 B of shared memory per workgroup. The tables show median total milliseconds. Each profile runs in a fresh process with one first trial and three repeats. The earlier [hybrid comparison](#hybrid-dag) covers the other five main layouts and a smaller Near-equal swap. Auto and Direct DAG are the [main comparison](#main-comparison) medians with a 1 MiB external grant. Auto can combine reverse waves with a DAG dispatch for residual cycles. The other columns force DAG execution and skip wave selection.

The actual route can be shared-only even with an external grant. A partition must fit all its boundary words. If the grant cannot fund a split, the workgroups process whole paths. The number of movement workgroups is capped at 65,535 per dispatch, with each group handling further segments in strides as needed.

The three capture inputs produce the same partition with external grants of 0, 512 and 4,096 B. The longest path lengths are 74, 59 and 142 words for Capture-254, Capture-261 and Capture-109 respectively. For each capture we requested only the 512 B hybrid grant, with actual external usage of zero. Both direct and shared DAG movement reach 65,535 workgroups. Direct DAG assigns a path segment to each lane, while the shared variant assigns it to a whole workgroup. Many lanes can be idle on short paths. Auto covers all three inputs with reverse waves and needs no scratch. Dashes mark redundant profiles that were omitted. Failed profiles have no reported median. Each GPU run used one pinned host CPU.

On the Arc, the timestamp query failed for all three forced shared capture runs before the host could verify the output. These rows report no time. The five device losses affected shared-only Random 256 and Random 1024 on both GPUs and hybrid Random 1024 with 512 B external on the Arc.

In the earlier hybrid comparison, Auto used the standard Reuse recorder on both GPUs with 896 KiB of external scratch at WA 1.461504. Full uses 2,220,906,456 B at WA 2.000000. On the RTX, Reuse takes 31.764 ms on the GPU versus 49.896 ms for Full. Scheduling and recording take 12.050 and 8.507 ms respectively for Reuse. Including host work, the medians are 53.879 and 50.612 ms. Increasing the hybrid grant from 512 B to 4 KiB raises movement workgroups from 132 to 1,026 on the RTX, while total time increases from 5,600.384 to 6,142.473 ms.

<!-- extended:start -->

### NVIDIA GeForce RTX 5060 Ti — additional layouts

| Layout | Auto | Direct DAG | Shared only | Hybrid 512 B | Hybrid 4096 B |
| --- | --- | --- | --- | --- | --- |
| Equal swap | 1.362 | 1.346 | 320.637 | 320.839 | 320.590 |
| Skew swap | 0.558 | 5.133 | 42.580 | 5.807 | 4.596 |
| Fibonacci swap | 1.111 | 49.007 | 584.228 | 53.283 | 48.936 |
| Random 16 | 0.718 | 18.197 | 257.040 | 22.263 | 18.277 |
| Random 64 | 2.435 | 75.171 | 1,839.910 | 92.131 | 80.251 |
| Random 256 | 11.570 | 417.668 | device lost | 489.542 | 426.119 |
| Random 1024 | 53.879 | 6,077.818 | device lost | 5,600.384 | 6,142.473 |
| Gaps 64 | 32.849 | 110.145 | 174.253 | 174.590 | 175.867 |
| Disjoint copy | 0.330 | 0.905 | 72.722 | 72.730 | 72.663 |
| Single cycle | 0.331 | 1.069 | 10.307 | 1.160 | 1.084 |
| Right shift 256 B | 0.534 | 4.021 | 8.523 | 6.315 | 5.173 |
| Left shift 256 B | 0.623 | 3.459 | 8.532 | 5.417 | 4.393 |
| Right shift 1048576 B | 0.633 | 4.242 | 8.392 | 8.395 | 8.353 |
| Left shift 1048576 B | 0.652 | 3.921 | 8.352 | 8.310 | 8.306 |
| Random 64 seed 20261226 | 0.828 | 2.457 | 53.999 | 2.351 | 2.200 |
| Aligned 256 seed 20261226 | 2.655 | 3.028 | 8.290 | 8.204 | 8.268 |
| Random 64 seed 20261227 | 0.669 | 2.365 | 33.091 | 2.158 | 2.079 |
| Aligned 256 seed 20261227 | 2.560 | 2.913 | 7.657 | 7.577 | 7.564 |
| Random 64 seed 512 | 0.821 | 2.390 | 72.968 | 2.095 | 2.115 |
| Aligned 256 seed 512 | 2.608 | 2.985 | 8.007 | 8.028 | 8.069 |
| Aligned 1024 | 12.747 | 13.907 | 59.223 | 95.633 | 71.470 |
| Capture-254 | 33.396 | 7,302.630 | — | 38,761.544 | — |
| Capture-261 | 24.122 | 4,502.614 | — | 35,327.869 | — |
| Capture-109 | 22.291 | 2,559.272 | — | 24,539.173 | — |

<details>
<summary>Timings (ms) and effective payload rate</summary>

| Layout | Profile | Repeats | First total | Total | Total min–max | GPU | GPU min–max | GB/s |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Equal swap | shared | 3 | 428.386 | 320.637 | 320.570–320.871 | 320.098 | 320.078–320.175 | 0.42 |
| Equal swap | hybrid 512 B | 3 | 427.171 | 320.839 | 320.818–321.051 | 320.090 | 320.024–320.108 | 0.42 |
| Equal swap | hybrid 4096 B | 3 | 429.284 | 320.590 | 320.557–320.903 | 320.071 | 320.051–320.081 | 0.42 |
| Skew swap | shared | 3 | 148.822 | 42.580 | 42.446–42.582 | 42.045 | 41.907–42.064 | 1.60 |
| Skew swap | hybrid 512 B | 3 | 213.255 | 5.807 | 5.794–5.817 | 5.360 | 5.345–5.370 | 12.52 |
| Skew swap | hybrid 4096 B | 3 | 212.386 | 4.596 | 4.580–4.614 | 4.137 | 4.131–4.138 | 16.22 |
| Fibonacci swap | shared | 3 | 690.537 | 584.228 | 583.944–584.707 | 583.632 | 583.333–583.835 | 0.17 |
| Fibonacci swap | hybrid 512 B | 3 | 260.570 | 53.283 | 53.183–53.505 | 52.635 | 52.530–52.671 | 1.84 |
| Fibonacci swap | hybrid 4096 B | 3 | 255.968 | 48.936 | 48.675–49.090 | 48.085 | 48.073–48.118 | 2.01 |
| Random 16 | shared | 3 | 363.762 | 257.040 | 257.013–257.192 | 256.470 | 256.421–256.562 | 0.14 |
| Random 16 | hybrid 512 B | 3 | 229.992 | 22.263 | 22.075–22.973 | 21.535 | 21.519–21.580 | 1.71 |
| Random 16 | hybrid 4096 B | 3 | 228.012 | 18.277 | 18.199–18.284 | 17.745 | 17.731–17.751 | 2.08 |
| Random 64 | shared | 3 | 1,948.140 | 1,839.910 | 1,839.896–1,840.017 | 1,838.834 | 1,838.251–1,838.941 | 0.07 |
| Random 64 | hybrid 512 B | 3 | 302.892 | 92.131 | 92.085–92.403 | 91.312 | 91.230–91.383 | 1.39 |
| Random 64 | hybrid 4096 B | 3 | 291.025 | 80.251 | 80.223–80.275 | 79.447 | 79.416–79.473 | 1.60 |
| Random 256 | hybrid 512 B | 3 | 698.576 | 489.542 | 488.371–489.800 | 487.422 | 486.481–487.890 | 1.12 |
| Random 256 | hybrid 4096 B | 3 | 634.743 | 426.119 | 425.775–437.941 | 424.234 | 424.158–436.290 | 1.29 |
| Random 1024 | hybrid 512 B | 3 | 5,804.689 | 5,600.384 | 5,598.090–5,601.207 | 5,590.510 | 5,590.400–5,591.038 | 0.40 |
| Random 1024 | hybrid 4096 B | 3 | 6,348.578 | 6,142.473 | 6,124.534–6,181.841 | 6,132.353 | 6,116.893–6,171.935 | 0.36 |
| Gaps 64 | shared | 3 | 281.460 | 174.253 | 174.028–174.315 | 172.768 | 172.752–172.895 | 0.85 |
| Gaps 64 | hybrid 512 B | 3 | 280.910 | 174.590 | 174.429–174.667 | 173.209 | 173.166–173.368 | 0.85 |
| Gaps 64 | hybrid 4096 B | 3 | 387.044 | 175.867 | 175.855–176.194 | 174.671 | 174.577–174.688 | 0.84 |
| Disjoint copy | shared | 3 | 178.487 | 72.722 | 72.717–72.764 | 72.199 | 72.198–72.200 | 0.23 |
| Disjoint copy | hybrid 512 B | 3 | 179.556 | 72.730 | 72.722–72.907 | 72.196 | 72.124–72.210 | 0.23 |
| Disjoint copy | hybrid 4096 B | 3 | 179.429 | 72.663 | 72.621–72.719 | 72.201 | 72.200–72.206 | 0.23 |
| Single cycle | shared | 3 | 116.494 | 10.307 | 10.278–10.331 | 9.899 | 9.894–9.908 | 1.69 |
| Single cycle | hybrid 512 B | 3 | 209.062 | 1.160 | 1.144–1.173 | 0.761 | 0.759–0.769 | 22.04 |
| Single cycle | hybrid 4096 B | 3 | 208.295 | 1.084 | 1.053–1.086 | 0.681 | 0.681–0.683 | 24.63 |
| Right shift 256 B | shared | 3 | 114.988 | 8.523 | 8.496–8.663 | 8.070 | 8.049–8.181 | 8.32 |
| Right shift 256 B | hybrid 512 B | 3 | 214.023 | 6.315 | 6.305–6.457 | 5.850 | 5.840–5.989 | 11.47 |
| Right shift 256 B | hybrid 4096 B | 3 | 212.416 | 5.173 | 5.162–5.227 | 4.723 | 4.685–4.745 | 14.21 |
| Left shift 256 B | shared | 3 | 114.904 | 8.532 | 8.475–8.537 | 8.070 | 8.031–8.096 | 8.32 |
| Left shift 256 B | hybrid 512 B | 3 | 212.897 | 5.417 | 5.344–5.471 | 4.916 | 4.897–5.019 | 13.65 |
| Left shift 256 B | hybrid 4096 B | 3 | 212.407 | 4.393 | 4.330–4.401 | 3.916 | 3.885–3.957 | 17.14 |
| Right shift 1048576 B | shared | 3 | 114.912 | 8.392 | 8.387–8.393 | 7.877 | 7.876–7.897 | 8.52 |
| Right shift 1048576 B | hybrid 512 B | 3 | 115.164 | 8.395 | 8.363–8.419 | 7.869 | 7.857–7.884 | 8.53 |
| Right shift 1048576 B | hybrid 4096 B | 3 | 118.541 | 8.353 | 8.349–8.355 | 7.859 | 7.858–7.873 | 8.54 |
| Left shift 1048576 B | shared | 3 | 114.632 | 8.352 | 8.326–8.352 | 7.820 | 7.819–7.845 | 8.58 |
| Left shift 1048576 B | hybrid 512 B | 3 | 114.611 | 8.310 | 8.307–8.312 | 7.819 | 7.817–7.821 | 8.58 |
| Left shift 1048576 B | hybrid 4096 B | 3 | 115.474 | 8.306 | 8.263–8.330 | 7.823 | 7.812–7.848 | 8.58 |
| Random 64 seed 20261226 | shared | 3 | 159.593 | 53.999 | 53.820–54.282 | 53.182 | 53.169–53.219 | 0.11 |
| Random 64 seed 20261226 | hybrid 512 B | 3 | 210.148 | 2.351 | 2.332–2.438 | 1.843 | 1.838–1.845 | 3.15 |
| Random 64 seed 20261226 | hybrid 4096 B | 3 | 209.782 | 2.200 | 2.195–2.266 | 1.706 | 1.704–1.718 | 3.41 |
| Aligned 256 seed 20261226 | shared | 3 | 114.952 | 8.290 | 8.243–8.333 | 7.591 | 7.567–7.672 | 3.02 |
| Aligned 256 seed 20261226 | hybrid 512 B | 3 | 115.085 | 8.204 | 8.171–8.289 | 7.564 | 7.537–7.587 | 3.03 |
| Aligned 256 seed 20261226 | hybrid 4096 B | 3 | 114.695 | 8.268 | 8.155–9.043 | 7.538 | 7.511–7.628 | 3.04 |
| Random 64 seed 20261227 | shared | 3 | 139.493 | 33.091 | 33.049–33.117 | 32.492 | 32.459–32.494 | 0.17 |
| Random 64 seed 20261227 | hybrid 512 B | 3 | 210.522 | 2.158 | 2.140–2.245 | 1.654 | 1.654–1.661 | 3.42 |
| Random 64 seed 20261227 | hybrid 4096 B | 3 | 209.662 | 2.079 | 2.058–2.137 | 1.593 | 1.583–1.595 | 3.55 |
| Aligned 256 seed 20261227 | shared | 3 | 114.152 | 7.657 | 7.594–7.680 | 6.982 | 6.972–6.990 | 3.19 |
| Aligned 256 seed 20261227 | hybrid 512 B | 3 | 113.902 | 7.577 | 7.497–7.615 | 6.964 | 6.950–6.983 | 3.20 |
| Aligned 256 seed 20261227 | hybrid 4096 B | 3 | 114.167 | 7.564 | 7.418–7.726 | 6.936 | 6.884–7.085 | 3.21 |
| Random 64 seed 512 | shared | 3 | 179.277 | 72.968 | 72.859–73.133 | 72.339 | 72.208–72.448 | 0.08 |
| Random 64 seed 512 | hybrid 512 B | 3 | 209.939 | 2.095 | 2.077–2.151 | 1.587 | 1.586–1.591 | 3.54 |
| Random 64 seed 512 | hybrid 4096 B | 3 | 209.082 | 2.115 | 2.108–2.185 | 1.629 | 1.622–1.637 | 3.45 |
| Aligned 256 seed 512 | shared | 3 | 114.589 | 8.007 | 7.980–8.178 | 7.393 | 7.348–7.480 | 3.10 |
| Aligned 256 seed 512 | hybrid 512 B | 3 | 114.317 | 8.028 | 7.977–8.048 | 7.399 | 7.338–7.416 | 3.09 |
| Aligned 256 seed 512 | hybrid 4096 B | 3 | 114.321 | 8.069 | 7.980–8.115 | 7.461 | 7.301–7.490 | 3.07 |
| Aligned 1024 | shared | 3 | 164.213 | 59.223 | 56.150–86.372 | 57.781 | 54.725–84.533 | 1.66 |
| Aligned 1024 | hybrid 512 B | 3 | 170.492 | 95.633 | 63.576–105.079 | 94.177 | 61.948–103.610 | 1.02 |
| Aligned 1024 | hybrid 4096 B | 3 | 199.948 | 71.470 | 63.509–86.783 | 69.706 | 61.551–85.203 | 1.38 |
| Capture-254 | hybrid 512 B | 3 | 39,359.842 | 38,761.544 | 38,756.725–39,222.851 | 38,758.396 | 38,753.188–39,219.407 | 0.10 |
| Capture-261 | hybrid 512 B | 3 | 35,352.523 | 35,327.869 | 35,298.771–35,372.938 | 35,323.862 | 35,295.452–35,369.019 | 0.11 |
| Capture-109 | hybrid 512 B | 3 | 24,685.544 | 24,539.173 | 24,537.940–24,558.891 | 24,537.678 | 24,536.445–24,557.469 | 0.17 |

</details>

<details>
<summary>Workgroups and writes</summary>

| Layout | Profile | Route | Save WGs | Move WGs | Shared B/WG | External peak B | External writes B | WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Equal swap | shared | shared | 0 | 65535 | 8 | 0 | 0 | 1.000000000 |
| Equal swap | hybrid 512 B | shared | 0 | 65535 | 8 | 0 | 0 | 1.000000000 |
| Equal swap | hybrid 4096 B | shared | 0 | 65535 | 8 | 0 | 0 | 1.000000000 |
| Skew swap | shared | shared | 0 | 1 | 512 | 0 | 0 | 1.000000000 |
| Skew swap | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000007629 |
| Skew swap | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000061035 |
| Fibonacci swap | shared | shared | 0 | 1 | 512 | 0 | 0 | 1.000000000 |
| Fibonacci swap | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000005298 |
| Fibonacci swap | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000042388 |
| Random 16 | shared | shared | 0 | 4 | 512 | 0 | 0 | 1.000000000 |
| Random 16 | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000013900 |
| Random 16 | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000111202 |
| Random 64 | shared | shared | 0 | 32 | 512 | 0 | 0 | 1.000000000 |
| Random 64 | hybrid 512 B | hybrid | 2 | 158 | 512 | 512 | 512 | 1.000004033 |
| Random 64 | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000032260 |
| Random 256 | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000000939 |
| Random 256 | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000007509 |
| Random 1024 | hybrid 512 B | hybrid | 2 | 132 | 512 | 512 | 512 | 1.000000231 |
| Random 1024 | hybrid 4096 B | hybrid | 9 | 1026 | 512 | 4,096 | 4,096 | 1.000001844 |
| Gaps 64 | shared | shared | 0 | 65535 | 512 | 0 | 0 | 1.000000000 |
| Gaps 64 | hybrid 512 B | shared | 0 | 65535 | 512 | 0 | 0 | 1.000000000 |
| Gaps 64 | hybrid 4096 B | hybrid | 3915 | 65535 | 512 | 4,072 | 4,072 | 1.000027813 |
| Disjoint copy | shared | shared | 0 | 65535 | 4 | 0 | 0 | 1.000000000 |
| Disjoint copy | hybrid 512 B | shared | 0 | 65535 | 4 | 0 | 0 | 1.000000000 |
| Disjoint copy | hybrid 4096 B | shared | 0 | 65535 | 4 | 0 | 0 | 1.000000000 |
| Single cycle | shared | shared | 0 | 1 | 512 | 0 | 0 | 1.000000000 |
| Single cycle | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000030518 |
| Single cycle | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000244141 |
| Right shift 256 B | shared | shared | 0 | 64 | 512 | 0 | 0 | 1.000000000 |
| Right shift 256 B | hybrid 512 B | hybrid | 2 | 192 | 512 | 512 | 512 | 1.000007629 |
| Right shift 256 B | hybrid 4096 B | hybrid | 9 | 1088 | 512 | 4,096 | 4,096 | 1.000061035 |
| Left shift 256 B | shared | shared | 0 | 64 | 512 | 0 | 0 | 1.000000000 |
| Left shift 256 B | hybrid 512 B | hybrid | 2 | 192 | 512 | 512 | 512 | 1.000007629 |
| Left shift 256 B | hybrid 4096 B | hybrid | 9 | 1088 | 512 | 4,096 | 4,096 | 1.000061035 |
| Right shift 1048576 B | shared | shared | 0 | 65535 | 256 | 0 | 0 | 1.000000000 |
| Right shift 1048576 B | hybrid 512 B | shared | 0 | 65535 | 256 | 0 | 0 | 1.000000000 |
| Right shift 1048576 B | hybrid 4096 B | shared | 0 | 65535 | 256 | 0 | 0 | 1.000000000 |
| Left shift 1048576 B | shared | shared | 0 | 65535 | 256 | 0 | 0 | 1.000000000 |
| Left shift 1048576 B | hybrid 512 B | shared | 0 | 65535 | 256 | 0 | 0 | 1.000000000 |
| Left shift 1048576 B | hybrid 4096 B | shared | 0 | 65535 | 256 | 0 | 0 | 1.000000000 |
| Random 64 seed 20261226 | shared | shared | 0 | 23 | 512 | 0 | 0 | 1.000000000 |
| Random 64 seed 20261226 | hybrid 512 B | hybrid | 2 | 139 | 512 | 488 | 488 | 1.000083930 |
| Random 64 seed 20261226 | hybrid 4096 B | hybrid | 9 | 1035 | 512 | 4,096 | 4,096 | 1.000704459 |
| Aligned 256 seed 20261226 | shared | shared | 0 | 20480 | 512 | 0 | 0 | 1.000000000 |
| Aligned 256 seed 20261226 | hybrid 512 B | shared | 0 | 20480 | 512 | 0 | 0 | 1.000000000 |
| Aligned 256 seed 20261226 | hybrid 4096 B | shared | 0 | 20480 | 512 | 0 | 0 | 1.000000000 |
| Random 64 seed 20261227 | shared | shared | 0 | 8 | 512 | 0 | 0 | 1.000000000 |
| Random 64 seed 20261227 | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000090610 |
| Random 64 seed 20261227 | hybrid 4096 B | hybrid | 8 | 1022 | 512 | 4,088 | 4,088 | 1.000723466 |
| Aligned 256 seed 20261227 | shared | shared | 0 | 3072 | 512 | 0 | 0 | 1.000000000 |
| Aligned 256 seed 20261227 | hybrid 512 B | shared | 0 | 3072 | 512 | 0 | 0 | 1.000000000 |
| Aligned 256 seed 20261227 | hybrid 4096 B | shared | 0 | 3072 | 512 | 0 | 0 | 1.000000000 |
| Random 64 seed 512 | shared | shared | 0 | 3 | 512 | 0 | 0 | 1.000000000 |
| Random 64 seed 512 | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000091147 |
| Random 64 seed 512 | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000729175 |
| Aligned 256 seed 512 | shared | shared | 0 | 9216 | 512 | 0 | 0 | 1.000000000 |
| Aligned 256 seed 512 | hybrid 512 B | shared | 0 | 9216 | 512 | 0 | 0 | 1.000000000 |
| Aligned 256 seed 512 | hybrid 4096 B | shared | 0 | 9216 | 512 | 0 | 0 | 1.000000000 |
| Aligned 1024 | shared | shared | 0 | 7168 | 512 | 0 | 0 | 1.000000000 |
| Aligned 1024 | hybrid 512 B | shared | 0 | 7168 | 512 | 0 | 0 | 1.000000000 |
| Aligned 1024 | hybrid 4096 B | shared | 0 | 7168 | 512 | 0 | 0 | 1.000000000 |
| Capture-254 | hybrid 512 B | shared | 0 | 65535 | 296 | 0 | 0 | 1.000000000 |
| Capture-261 | hybrid 512 B | shared | 0 | 65535 | 236 | 0 | 0 | 1.000000000 |
| Capture-109 | hybrid 512 B | shared | 0 | 65535 | 512 | 0 | 0 | 1.000000000 |

</details>

### Intel(R) Arc(tm) A770 Graphics (DG2) — additional layouts

| Layout | Auto | Direct DAG | Shared only | Hybrid 512 B | Hybrid 4096 B |
| --- | --- | --- | --- | --- | --- |
| Skew swap | 1.497 | 4.544 | 159.510 | 17.663 | 6.317 |
| Fibonacci swap | 1.744 | 54.447 | 6,120.554 | 379.268 | 59.258 |
| Random 16 | 1.125 | 26.955 | 1,801.839 | 198.595 | 29.351 |
| Random 64 | 3.703 | 61.107 | 10,051.507 | 666.129 | 106.915 |
| Random 256 | 28.975 | 309.053 | device lost | 3,485.758 | 519.604 |
| Random 1024 | 98.318 | 1,192.576 | device lost | device lost | 3,047.445 |
| Equal swap | 4.094 | 4.087 | 1,936.945 | 1,935.809 | 1,929.500 |
| Gaps 64 | 61.974 | 153.072 | 1,308.585 | 1,307.827 | 1,313.900 |
| Disjoint copy | 0.623 | 7.061 | 475.126 | 476.221 | 476.405 |
| Single cycle | 0.863 | 2.470 | 42.793 | 5.357 | 1.547 |
| Right shift 256 B | 1.468 | 3.965 | 8.568 | 18.615 | 9.214 |
| Left shift 256 B | 1.466 | 3.958 | 8.718 | 21.435 | 9.926 |
| Right shift 1048576 B | 1.230 | 4.722 | 101.668 | 101.500 | 102.342 |
| Left shift 1048576 B | 1.080 | 4.711 | 102.786 | 103.006 | 102.765 |
| Random 64 seed 20261226 | 1.973 | 14.114 | 297.545 | 35.857 | 16.158 |
| Aligned 256 seed 20261226 | 6.695 | 7.021 | 53.654 | 53.631 | 53.260 |
| Random 64 seed 20261227 | 1.769 | 13.663 | 184.567 | 31.256 | 9.120 |
| Aligned 256 seed 20261227 | 6.332 | 7.057 | 71.365 | 68.076 | 70.413 |
| Random 64 seed 512 | 2.078 | 14.943 | 412.174 | 31.160 | 9.589 |
| Aligned 256 seed 512 | 6.521 | 7.111 | 68.600 | 68.176 | 66.768 |
| Aligned 1024 | 26.386 | 22.534 | 347.561 | 348.153 | 298.137 |
| Capture-254 | 77.620 | 7,819.839 | — | timestamp failed | — |
| Capture-261 | 59.739 | 5,325.601 | — | timestamp failed | — |
| Capture-109 | 43.716 | 2,936.522 | — | timestamp failed | — |

<details>
<summary>Timings (ms) and effective payload rate</summary>

| Layout | Profile | Repeats | First total | Total | Total min–max | GPU | GPU min–max | GB/s |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Skew swap | shared | 3 | 188.140 | 159.510 | 159.294–159.741 | 158.726 | 158.720–158.905 | 0.42 |
| Skew swap | hybrid 512 B | 3 | 19.126 | 17.663 | 17.575–18.892 | 17.114 | 17.103–18.407 | 3.92 |
| Skew swap | hybrid 4096 B | 3 | 9.109 | 6.317 | 6.259–6.326 | 5.793 | 5.763–5.818 | 11.58 |
| Fibonacci swap | shared | 3 | 6,133.016 | 6,120.554 | 6,119.944–6,128.485 | 6,120.372 | 6,119.818–6,128.312 | 0.02 |
| Fibonacci swap | hybrid 512 B | 3 | 388.481 | 379.268 | 379.108–379.361 | 378.358 | 378.346–378.853 | 0.26 |
| Fibonacci swap | hybrid 4096 B | 3 | 74.296 | 59.258 | 59.165–62.186 | 58.182 | 58.136–61.661 | 1.66 |
| Random 16 | shared | 3 | 1,814.265 | 1,801.839 | 1,801.521–1,801.858 | 1,801.258 | 1,801.241–1,801.412 | 0.02 |
| Random 16 | hybrid 512 B | 3 | 212.436 | 198.595 | 198.592–198.606 | 197.766 | 197.752–197.771 | 0.19 |
| Random 16 | hybrid 4096 B | 3 | 33.330 | 29.351 | 29.327–29.592 | 28.876 | 28.872–28.900 | 1.28 |
| Random 64 | shared | 3 | 10,052.877 | 10,051.507 | 10,049.696–10,051.827 | 10,051.753 | 10,049.681–10,051.795 | 0.01 |
| Random 64 | hybrid 512 B | 3 | 663.744 | 666.129 | 657.951–683.478 | 665.053 | 657.206–682.430 | 0.19 |
| Random 64 | hybrid 4096 B | 3 | 126.670 | 106.915 | 101.777–109.484 | 105.726 | 100.571–108.307 | 1.20 |
| Random 256 | hybrid 512 B | 3 | 3,478.038 | 3,485.758 | 3,485.308–3,485.795 | 3,483.379 | 3,483.266–3,483.897 | 0.16 |
| Random 256 | hybrid 4096 B | 3 | 511.099 | 519.604 | 511.909–519.708 | 516.791 | 509.792–517.579 | 1.06 |
| Random 1024 | hybrid 4096 B | 3 | 3,069.799 | 3,047.445 | 3,038.399–3,059.161 | 3,037.585 | 3,028.483–3,049.015 | 0.73 |
| Equal swap | shared | 3 | 1,941.706 | 1,936.945 | 1,935.066–1,941.761 | 1,936.566 | 1,934.740–1,941.436 | 0.07 |
| Equal swap | hybrid 512 B | 3 | 1,952.294 | 1,935.809 | 1,934.755–1,939.305 | 1,935.394 | 1,934.305–1,938.956 | 0.07 |
| Equal swap | hybrid 4096 B | 3 | 4,006.797 | 1,929.500 | 1,928.257–1,929.554 | 1,928.812 | 1,927.940–1,928.952 | 0.07 |
| Gaps 64 | shared | 3 | 1,322.352 | 1,308.585 | 1,304.165–1,309.548 | 1,306.812 | 1,302.734–1,307.871 | 0.11 |
| Gaps 64 | hybrid 512 B | 3 | 1,321.402 | 1,307.827 | 1,303.386–1,308.588 | 1,306.426 | 1,301.871–1,306.773 | 0.11 |
| Gaps 64 | hybrid 4096 B | 3 | 1,339.588 | 1,313.900 | 1,308.896–1,314.947 | 1,312.429 | 1,307.337–1,313.550 | 0.11 |
| Disjoint copy | shared | 3 | 478.405 | 475.126 | 474.773–476.968 | 474.447 | 474.375–476.115 | 0.04 |
| Disjoint copy | hybrid 512 B | 3 | 478.549 | 476.221 | 475.795–476.478 | 475.498 | 475.127–476.015 | 0.04 |
| Disjoint copy | hybrid 4096 B | 3 | 2,513.918 | 476.405 | 474.836–476.757 | 475.989 | 474.382–476.010 | 0.04 |
| Single cycle | shared | 3 | 49.884 | 42.793 | 40.440–45.503 | 41.959 | 39.887–44.701 | 0.40 |
| Single cycle | hybrid 512 B | 3 | 7.932 | 5.357 | 5.322–5.401 | 4.917 | 4.917–4.925 | 3.41 |
| Single cycle | hybrid 4096 B | 3 | 3.808 | 1.547 | 1.518–1.660 | 1.164 | 1.137–1.171 | 14.42 |
| Right shift 256 B | shared | 3 | 10.477 | 8.568 | 8.139–8.777 | 8.029 | 7.633–8.222 | 8.36 |
| Right shift 256 B | hybrid 512 B | 3 | 19.773 | 18.615 | 18.567–18.626 | 18.109 | 18.103–18.126 | 3.71 |
| Right shift 256 B | hybrid 4096 B | 3 | 11.888 | 9.214 | 9.199–9.224 | 8.715 | 8.691–8.715 | 7.70 |
| Left shift 256 B | shared | 3 | 10.403 | 8.718 | 8.554–9.009 | 8.182 | 8.039–8.471 | 8.20 |
| Left shift 256 B | hybrid 512 B | 3 | 24.228 | 21.435 | 21.396–21.906 | 20.914 | 20.890–21.392 | 3.21 |
| Left shift 256 B | hybrid 4096 B | 3 | 12.899 | 9.926 | 9.892–9.962 | 9.398 | 9.372–9.443 | 7.14 |
| Right shift 1048576 B | shared | 3 | 115.253 | 101.668 | 101.568–102.290 | 101.176 | 101.127–101.586 | 0.66 |
| Right shift 1048576 B | hybrid 512 B | 3 | 110.372 | 101.500 | 101.429–102.258 | 100.847 | 100.626–101.412 | 0.67 |
| Right shift 1048576 B | hybrid 4096 B | 3 | 2,141.703 | 102.342 | 101.719–120.153 | 101.339 | 100.800–119.232 | 0.66 |
| Left shift 1048576 B | shared | 3 | 116.319 | 102.786 | 102.599–102.974 | 102.135 | 102.089–102.175 | 0.66 |
| Left shift 1048576 B | hybrid 512 B | 3 | 112.171 | 103.006 | 102.608–103.074 | 102.411 | 102.047–102.456 | 0.66 |
| Left shift 1048576 B | hybrid 4096 B | 3 | 114.008 | 102.765 | 102.598–102.931 | 102.213 | 102.207–102.362 | 0.66 |
| Random 64 seed 20261226 | shared | 3 | 299.011 | 297.545 | 295.083–302.219 | 296.942 | 294.472–301.702 | 0.02 |
| Random 64 seed 20261226 | hybrid 512 B | 3 | 47.512 | 35.857 | 35.857–35.987 | 35.182 | 35.177–35.239 | 0.17 |
| Random 64 seed 20261226 | hybrid 4096 B | 3 | 18.436 | 16.158 | 16.095–16.269 | 15.557 | 15.539–15.561 | 0.37 |
| Aligned 256 seed 20261226 | shared | 3 | 66.174 | 53.654 | 52.659–53.725 | 52.503 | 51.864–52.562 | 0.44 |
| Aligned 256 seed 20261226 | hybrid 512 B | 3 | 72.878 | 53.631 | 53.532–53.729 | 52.640 | 52.551–52.713 | 0.44 |
| Aligned 256 seed 20261226 | hybrid 4096 B | 3 | 63.187 | 53.260 | 53.105–53.409 | 52.352 | 52.087–52.477 | 0.44 |
| Random 64 seed 20261227 | shared | 3 | 190.605 | 184.567 | 182.093–186.362 | 183.655 | 181.109–185.166 | 0.03 |
| Random 64 seed 20261227 | hybrid 512 B | 3 | 43.360 | 31.256 | 31.129–31.262 | 30.349 | 30.349–30.351 | 0.19 |
| Random 64 seed 20261227 | hybrid 4096 B | 3 | 11.333 | 9.120 | 9.107–9.181 | 8.604 | 8.595–8.609 | 0.66 |
| Aligned 256 seed 20261227 | shared | 3 | 81.036 | 71.365 | 66.723–80.735 | 70.407 | 65.962–79.712 | 0.32 |
| Aligned 256 seed 20261227 | hybrid 512 B | 3 | 85.571 | 68.076 | 67.606–72.914 | 67.062 | 66.547–72.266 | 0.33 |
| Aligned 256 seed 20261227 | hybrid 4096 B | 3 | 76.710 | 70.413 | 68.096–71.120 | 69.713 | 67.013–70.071 | 0.32 |
| Random 64 seed 512 | shared | 3 | 413.522 | 412.174 | 411.982–412.412 | 411.298 | 411.289–411.311 | 0.01 |
| Random 64 seed 512 | hybrid 512 B | 3 | 46.142 | 31.160 | 31.145–31.273 | 30.208 | 30.207–30.210 | 0.19 |
| Random 64 seed 512 | hybrid 4096 B | 3 | 12.150 | 9.589 | 9.545–9.643 | 9.057 | 9.008–9.072 | 0.62 |
| Aligned 256 seed 512 | shared | 3 | 83.287 | 68.600 | 67.085–68.684 | 67.841 | 66.345–67.856 | 0.34 |
| Aligned 256 seed 512 | hybrid 512 B | 3 | 83.673 | 68.176 | 67.693–69.633 | 67.383 | 66.623–68.885 | 0.34 |
| Aligned 256 seed 512 | hybrid 4096 B | 3 | 76.131 | 66.768 | 66.766–68.894 | 66.084 | 66.045–67.826 | 0.35 |
| Aligned 1024 | shared | 3 | 333.360 | 347.561 | 295.228–347.613 | 345.615 | 293.015–345.785 | 0.28 |
| Aligned 1024 | hybrid 512 B | 3 | 354.492 | 348.153 | 297.772–358.198 | 346.502 | 295.263–356.118 | 0.28 |
| Aligned 1024 | hybrid 4096 B | 3 | 355.212 | 298.137 | 294.768–300.682 | 296.186 | 292.534–298.830 | 0.32 |

</details>

<details>
<summary>Workgroups and writes</summary>

| Layout | Profile | Route | Save WGs | Move WGs | Shared B/WG | External peak B | External writes B | WA |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Skew swap | shared | shared | 0 | 1 | 512 | 0 | 0 | 1.000000000 |
| Skew swap | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000007629 |
| Skew swap | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000061035 |
| Fibonacci swap | shared | shared | 0 | 1 | 512 | 0 | 0 | 1.000000000 |
| Fibonacci swap | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000005298 |
| Fibonacci swap | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000042388 |
| Random 16 | shared | shared | 0 | 4 | 512 | 0 | 0 | 1.000000000 |
| Random 16 | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000013900 |
| Random 16 | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000111202 |
| Random 64 | shared | shared | 0 | 32 | 512 | 0 | 0 | 1.000000000 |
| Random 64 | hybrid 512 B | hybrid | 2 | 158 | 512 | 512 | 512 | 1.000004033 |
| Random 64 | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000032260 |
| Random 256 | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000000939 |
| Random 256 | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000007509 |
| Random 1024 | hybrid 4096 B | hybrid | 9 | 1026 | 512 | 4,096 | 4,096 | 1.000001844 |
| Equal swap | shared | shared | 0 | 65535 | 8 | 0 | 0 | 1.000000000 |
| Equal swap | hybrid 512 B | shared | 0 | 65535 | 8 | 0 | 0 | 1.000000000 |
| Equal swap | hybrid 4096 B | shared | 0 | 65535 | 8 | 0 | 0 | 1.000000000 |
| Gaps 64 | shared | shared | 0 | 65535 | 512 | 0 | 0 | 1.000000000 |
| Gaps 64 | hybrid 512 B | shared | 0 | 65535 | 512 | 0 | 0 | 1.000000000 |
| Gaps 64 | hybrid 4096 B | hybrid | 3915 | 65535 | 512 | 4,072 | 4,072 | 1.000027813 |
| Disjoint copy | shared | shared | 0 | 65535 | 4 | 0 | 0 | 1.000000000 |
| Disjoint copy | hybrid 512 B | shared | 0 | 65535 | 4 | 0 | 0 | 1.000000000 |
| Disjoint copy | hybrid 4096 B | shared | 0 | 65535 | 4 | 0 | 0 | 1.000000000 |
| Single cycle | shared | shared | 0 | 1 | 512 | 0 | 0 | 1.000000000 |
| Single cycle | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000030518 |
| Single cycle | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000244141 |
| Right shift 256 B | shared | shared | 0 | 64 | 512 | 0 | 0 | 1.000000000 |
| Right shift 256 B | hybrid 512 B | hybrid | 2 | 192 | 512 | 512 | 512 | 1.000007629 |
| Right shift 256 B | hybrid 4096 B | hybrid | 9 | 1088 | 512 | 4,096 | 4,096 | 1.000061035 |
| Left shift 256 B | shared | shared | 0 | 64 | 512 | 0 | 0 | 1.000000000 |
| Left shift 256 B | hybrid 512 B | hybrid | 2 | 192 | 512 | 512 | 512 | 1.000007629 |
| Left shift 256 B | hybrid 4096 B | hybrid | 9 | 1088 | 512 | 4,096 | 4,096 | 1.000061035 |
| Right shift 1048576 B | shared | shared | 0 | 65535 | 256 | 0 | 0 | 1.000000000 |
| Right shift 1048576 B | hybrid 512 B | shared | 0 | 65535 | 256 | 0 | 0 | 1.000000000 |
| Right shift 1048576 B | hybrid 4096 B | shared | 0 | 65535 | 256 | 0 | 0 | 1.000000000 |
| Left shift 1048576 B | shared | shared | 0 | 65535 | 256 | 0 | 0 | 1.000000000 |
| Left shift 1048576 B | hybrid 512 B | shared | 0 | 65535 | 256 | 0 | 0 | 1.000000000 |
| Left shift 1048576 B | hybrid 4096 B | shared | 0 | 65535 | 256 | 0 | 0 | 1.000000000 |
| Random 64 seed 20261226 | shared | shared | 0 | 23 | 512 | 0 | 0 | 1.000000000 |
| Random 64 seed 20261226 | hybrid 512 B | hybrid | 2 | 139 | 512 | 488 | 488 | 1.000083930 |
| Random 64 seed 20261226 | hybrid 4096 B | hybrid | 9 | 1035 | 512 | 4,096 | 4,096 | 1.000704459 |
| Aligned 256 seed 20261226 | shared | shared | 0 | 20480 | 512 | 0 | 0 | 1.000000000 |
| Aligned 256 seed 20261226 | hybrid 512 B | shared | 0 | 20480 | 512 | 0 | 0 | 1.000000000 |
| Aligned 256 seed 20261226 | hybrid 4096 B | shared | 0 | 20480 | 512 | 0 | 0 | 1.000000000 |
| Random 64 seed 20261227 | shared | shared | 0 | 8 | 512 | 0 | 0 | 1.000000000 |
| Random 64 seed 20261227 | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000090610 |
| Random 64 seed 20261227 | hybrid 4096 B | hybrid | 8 | 1022 | 512 | 4,088 | 4,088 | 1.000723466 |
| Aligned 256 seed 20261227 | shared | shared | 0 | 3072 | 512 | 0 | 0 | 1.000000000 |
| Aligned 256 seed 20261227 | hybrid 512 B | shared | 0 | 3072 | 512 | 0 | 0 | 1.000000000 |
| Aligned 256 seed 20261227 | hybrid 4096 B | shared | 0 | 3072 | 512 | 0 | 0 | 1.000000000 |
| Random 64 seed 512 | shared | shared | 0 | 3 | 512 | 0 | 0 | 1.000000000 |
| Random 64 seed 512 | hybrid 512 B | hybrid | 1 | 128 | 512 | 512 | 512 | 1.000091147 |
| Random 64 seed 512 | hybrid 4096 B | hybrid | 8 | 1024 | 512 | 4,096 | 4,096 | 1.000729175 |
| Aligned 256 seed 512 | shared | shared | 0 | 9216 | 512 | 0 | 0 | 1.000000000 |
| Aligned 256 seed 512 | hybrid 512 B | shared | 0 | 9216 | 512 | 0 | 0 | 1.000000000 |
| Aligned 256 seed 512 | hybrid 4096 B | shared | 0 | 9216 | 512 | 0 | 0 | 1.000000000 |
| Aligned 1024 | shared | shared | 0 | 7168 | 512 | 0 | 0 | 1.000000000 |
| Aligned 1024 | hybrid 512 B | shared | 0 | 7168 | 512 | 0 | 0 | 1.000000000 |
| Aligned 1024 | hybrid 4096 B | shared | 0 | 7168 | 512 | 0 | 0 | 1.000000000 |

</details>

<!-- extended:end -->

## Comparison with Vulformer

The upstream timings are fresh runs of Vulformer’s `measure_compressed_relocation` at `e9a7350ec`, the PR #512 revision with the same planner, schedule compiler, recorder and relocation shaders as the port's source commit. This binary used Clang 21.1.8 and Release `-O2 -UNDEBUG -D_GLIBCXX_ASSERTIONS`, with SPIR-V built by `glslang -V`. It receives the same move records and uses a 1 MiB grant and WA cap 2.000. Each layout starts a separate process and uses the median of three repetitions after the first sample. The original harness uses its own Vulkan runtime, backing allocation, pipeline and fence management, and an oracle reconstructed from its input pattern.

Count parity compares moved, managed and scratch writes, peak scratch, waves, dispatches, barriers, copy regions, and total movement commands. The labels describe the same schedule at different levels of detail. For example, Vulformer’s private-word `direct_cycle` is a path within the sample’s `dag` route.

<!-- upstream:start -->

| GPU | Layout | Sample route | Vulformer path | Vulformer GPU (ms) | Sample GPU (ms) | Vulformer first total (ms) | Vulformer total (ms) | Sample total (ms) | Vulformer record (ms) | Sample record (ms) | Traffic and command counts |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| RTX 5060 Ti | Equal swap | dag | direct_cycle | 0.807 | 0.888 | 23.677 | 1.085 | 1.362 | 0.129 | 0.397 | Match |
| RTX 5060 Ti | Fibonacci swap | reuse | reuse | 0.674 | 0.696 | 18.385 | 0.866 | 1.111 | 0.092 | 0.327 | Match |
| RTX 5060 Ti | Three blocks | snapshot | snapshot | 0.702 | 0.737 | 18.198 | 0.856 | 1.127 | 0.059 | 0.296 | Match |
| RTX 5060 Ti | Random 1024 | reuse | reuse | 31.981 | 31.764 | 85.923 | 56.918 | 53.879 | 9.706 | 8.507 | Match |
| RTX 5060 Ti | Right shift 4096 B | waves | memmove | 0.298 | 0.323 | 40.351 | 0.392 | 0.599 | 0.032 | 0.226 | Match |
| RTX 5060 Ti | Capture-109 | waves | reverse_wave+memmove | 20.808 | 20.872 | 63.000 | 22.202 | 22.291 | 0.589 | 0.788 | Match |
| Arc A770 | Equal swap | dag | direct_cycle | 3.665 | 3.583 | 3.991 | 4.148 | 4.094 | 0.057 | 0.089 | Match |
| Arc A770 | Fibonacci swap | reuse | reuse | 3.114 | 1.301 | 3.908 | 3.641 | 1.744 | 0.066 | 0.086 | Match |
| Arc A770 | Three blocks | snapshot | snapshot | 2.721 | 2.239 | 2.954 | 3.161 | 2.698 | 0.044 | 0.063 | Match |
| Arc A770 | Random 1024 | reuse | reuse | 80.645 | 74.130 | 142.171 | 101.395 | 98.318 | 4.940 | 3.495 | Match |
| Arc A770 | Right shift 4096 B | waves | memmove | 1.744 | 1.700 | 2.059 | 2.154 | 2.107 | 0.020 | 0.044 | Match |
| Arc A770 | Capture-109 | waves | reverse_wave+memmove | 39.057 | 39.189 | 49.015 | 45.996 | 43.716 | 4.548 | 3.323 | Match |

<!-- upstream:end -->

On the RTX, the standalone GPU times are close to the original runtime's. For the short GPU operations, command recording takes about 0.19–0.27 ms longer in the sample. The sample creates its batch fence and timestamp pool during recording and uses its own command allocation path. Vulformer reuses its runtime's command and fence resources and creates the measurement query pool before the timed block.

Arc Fibonacci swap shows a larger spread. An additional five-repeat run of standalone Auto in isolation gave 2.357 ms of GPU time. Repeating the main interleaved order gave 2.008 ms. In Vulformer, consecutive Auto trials gave 3.104 ms before interleaving, 1.388 ms when interleaved with DAG, and 1.791 ms in the subsequent consecutive trials. Within the standalone runtime, substituting the exact Vulformer SPIR-V and moving the active backing and scratch offsets from 128 bytes to zero yielded Fibonacci medians between 2.342 and 2.364 ms across all four combinations. Equal swap stayed between 3.579 and 3.580 ms in the same controls. The Fibonacci timing depends on the preceding GPU workload even when the schedule and recorded counts match.

The optional [upstream replay helper](vulkan/compare_upstream.py) accepts an existing Vulformer measure executable alongside its matching shared library. Supply `main/fixtures.jsonl`, a destination JSONL path, the device index to ICD mappings, and each requested `--layout`. Pass its output to `vulkan/report.py` using `--upstream` to regenerate the comparison table.
