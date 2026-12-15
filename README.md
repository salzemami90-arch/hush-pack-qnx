# Hush Pack — Find · Train · Monitor · Protect

[Watch the QNX 8.0 demo on YouTube](https://youtu.be/L8r22u-7Hs4)

## Start here

Open **http://127.0.0.1:8962/** if the bridge is running. The English focus view is the default. The full English and Arabic interface remains available at `/lab`. Use one tab at a time to operate a simulated target.

## Four ways to explore the demo

Each path opens an existing view. The monitor runs in C on QNX 8.0 in QEMU. The browser displays decisions from four virtual collars.

| Path | What to try | What to look for |
| --- | --- | --- |
| **Find** | Select Brave in Find My Pets and run the clear-sky simulation. Repeat with blocked sky. | A reported position can already be stale. The last known point stays visible if delivery fails. |
| **Train** | Start a Free Play outing. When Brave is more than 2 m away, select him and tap the call button. | The time to start moving back and the time to arrive are separate. End the outing to save the report. |
| **Monitor** | Start an outing and select a dog. Compare the activity and pulse cards. For indoor activity open Home Mode. | A missing signal stays unknown. The display shows valid simulated pulse samples only. |
| **Protect** | From the main screen choose Bella · late report and play the scene. For range alerts choose All modes and Free Play. | Brave reports first. Bella began barking 40 ms earlier. The report order stays intact. |

An arrival requires 300 ms inside 1.5 m within the ten-second recall window. A dog can start returning and enter the zone too late to confirm arrival.

End an active session before changing experiments. The clock test uses a separate QNX instance. The search, recall and wellness examples simulate inputs. There is no live tracking service, audio recognition, medical diagnosis or physical device.

### What happens when one collar drops out?

Open [Clock test](http://127.0.0.1:8962/stress) after following [Run from source](#run-from-source). Select **Run stress test**. Look for **Offline**, **Replay**, **Close call** and **Lost data**. The first trace follows Bella and Brave. The complete run rotates the missing collar through Bella, Estella, Brave and Blessy, with 30 outages each. The worker considers all four bark onsets.

`src/collar_clock.c` estimates clock offset and drift from two noisy reference signals 10 seconds apart. The fixture applies offsets up to ±1.8 seconds and constant drift up to ±450 parts per million. A conservative bound allows 500 microseconds of reference error per signal plus extrapolation and rounding. The worker rejects invalid calibration and expired mappings. `src/bark.c` receives simulated scores sampled every 20 ms. The earliest onset must be separated from every other observed onset by more than one sample plus both clock bounds. A missing sequence prevents a definitive order. The fixture tests a 250 ms silence timeout and a 2.5 second outage with or without 125 buffered samples.

| Cases | What the test expects |
| --- | --- |
| 40 recoverable leads | A late packet reveals an earlier bark |
| 40 close calls | Uncertainty covers the gap, so the first dog remains unknown |
| 40 permanent losses | The link returns but the missing bark cannot be inferred |
| 80 connected controls | Both orders are exercised without an outage |

Of 240,000 scheduled samples, 235,000 arrive, including 10,000 restored from buffers. Another 5,000 are intentionally lost. An extra 200 duplicates must be refused. The clock model applies to this stress experiment. The interactive delay demo below uses one shared simulated clock. Real microphones, packet reordering within a collar, nonlinear clock drift, actual radios and native notifications still require separate validation.

### Verify the QNX work

The source builds two QNX 8.0 x86_64 images. The interactive app and stress test use separate guests. The latter runs under QEMU TCG with one virtual CPU, 256 MiB, no network and no disk. On the target, `src/stress.c` generates accelerated logical frames. `src/stress_ipc.h` creates a private QNX channel. Within one process a sender thread calls `MsgSend`, a worker calls `MsgReceive`, processes the frame in C and returns a `MsgReply`. Every completed exchange is measured with `ClockCycles`. The browser shows records transmitted from the guest over the serial port. The browser and Python bridge do not decide the result.

* Run `python3 stress_runner.py` for a standalone test after building, or `python3 tests/integration_stress.py` against the idle running bridge. The integration check requires a second launch to be refused and the API, disk record and raw serial output to agree. It independently verifies expected states and checks the timing target.
* The sample [run record](examples/qnx-run.json) contains the target identity, image digest, stage readings and measured percentiles from one run. The interface never reads this file. Every new run produces `logs/stress-*/summary.json` and `serial.log`. Timing and image hashes can vary between builds and runs.
* Timing measures a worker round trip inside a virtual guest under the observed host load. The experiment excludes serial output, inspection pauses, host rendering, disk latency and physical sensors. The engineering target is one sample interval per batch. A finite run cannot prove a worst-case response bound. The clock test reports frames taking 20 ms or more separately from its functional verdict. The integration test requires zero such frames.

### A late collar report

Select **Bella · late report** and press **Play delay** or **Replay delay**. The guest holds Bella's entire virtual sample sequence for 2.5 seconds before the bark detector sees it. Brave's onset is at 1.040 s. He reports first, so a provisional report appears. Bella's original onset at 1.000 s arrives later. QNX compares the original timestamps, corrects the order and keeps the alert history in delivery order. Estella and Blessy are quiet controls. The dotted line runs to the arrival of the first positive sample at the guest, before two-sample confirmation.

Choose **Late + 20 ms** to verify that a one-sample difference does not assign a leader. Run `python3 tests/integration_delayed.py` against the idle guest. The test checks that delayed data is absent before arrival, each bark lasts 600 ms, the report order is retained and new runs clear earlier conclusions. The two reported times share a simulated clock. Hardware drift, real microphones, radio jitter and native phone notifications are outside this test.

### Who barked first?

Select **40 ms apart**, then play the scene. Repeat with **Reverse order** and **Same instant**. Select **20 ms apart** to see the conservative one-sample boundary. The first two distinct virtual collars share the QNX clock. Each start gets its own alert even when attribution is unresolved. A short pause within an episode and a separate later episode demonstrate the silence rule. The first detected dog is not necessarily the trigger.

QNX C owns the sample stream, confirmation, silence gap, timestamps and comparison. The stand-alone burst sends compact serial frames while other modes are idle. The bridge updates only the matching run and forwards events over a local server-sent event stream. Browser polling reconciles history. The browser records two animation callbacks as a visible-render proxy. That timing is separate from detection, subject to clock uncertainty and does not measure delivery to a phone or watch. There is no audio classifier or real sensor in this build.

Open [All modes](http://127.0.0.1:8962/lab) for the existing activities, home, wellness, training and range features. [Find My Pets](http://127.0.0.1:8962/lab#lost) simulates delivery, obstructed sky and old reports. No live radio or satellite connection is used.

With the bridge idle, run `python3 tests/integration_bark.py`, `python3 tests/integration_order.py` and `python3 tests/integration_lost.py` sequentially. Tests start simulated sessions, so avoid concurrent operator actions.

## Run from source

The reference setup is macOS on Apple silicon with Python 3, QEMU x86 system emulation, Docker with linux/amd64 support, and a separately licensed Linux QNX SDP 8.0 installation with x86_64 tools and target packages. Only the prepared host has been tested. The Dockerfile describes the build host. It contains no SDK, licenses or project data.

1. Set `QNX_SDP_ROOT` to the absolute path containing `qnxsdp-env.sh` if different from `~/QNX-Lab-2026/qnx800`. The build expects the local QNX licensing files under `~/.qnx/license`. The SDK and license mounts are read-only. Ensure the project and SDK paths are available to Docker.
2. Only if the build image is missing on your own machine, build it from this folder with `docker build --platform linux/amd64 -t qnx-lab-build:ubuntu22 .`. Preparing that image requires network access. The existing prepared image is used here.
3. Run `python3 build.py`. It invokes `qcc -Vgcc_ntox86_64` and `mkifs` in a container without networking. The local images are `build/demo.ifs` and `build/stress.ifs`. Do not redistribute QNX binaries or the SDK.
4. Start `python3 bridge.py` once. Alternatively open `Start-Demo.command` on the prepared Mac. The bridge launches QEMU with networking disabled and reads serial JSON. Check the guest version and tests in the footer. Stop the bridge from its own terminal with Ctrl+C.
5. Inspect `logs/` locally for build output, QNX telemetry, test results and command receipts. Original snapshots, local disks and earlier logs were deliberately excluded from the source copy.

## Source and dependencies

This repository contains only the standalone simulation, tests, user interface and selected synthetic results. The QNX SDK and runtime require a separate license. Keep build outputs, session logs, runtime disks, credentials and QNX license files out of the repository.

## License

This standalone QNX simulation is licensed under the [GNU General Public License, version 3 only](LICENSE) (`GPL-3.0-only`). You may use, modify and redistribute it under the terms of that license. It comes without warranty.

The QNX SDK and runtime are separate dependencies. They are not included in this repository or covered by this license.
