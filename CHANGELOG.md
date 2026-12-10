# Changelog
All notable changes to the webrtc package will be documented in this file.

The format is based on [Keep a Changelog](http://keepachangelog.com/en/1.0.0/)
and this project adheres to [Semantic Versioning](http://semver.org/spec/v2.0.0.html).

## [Unreleased]

## [3.3.0-skgd.3] - 2026-12-10

The macOS native plugin (`libwebrtc.dylib`) is now built from this fork too, by the "Native plugin (macOS)" workflow.
Until now it was Unity's 3.3.0 binary. Windows and Linux rebuilt from the same commit.

### Fixed

- Use-after-free in native logging: calling `WebRTC.ConfigureNativeLogging(true, ...)` a second time (e.g. two Play
  sessions without a domain reload) freed the previous log sink while libwebrtc still had it registered, and the next
  native log line crashed (`rtc::LogMessage::~LogMessage`, seen on Editor quit from `~WebRtcVoiceEngine`).
  `UnityLogStream::AddLogStream` now unregisters the old sink first.
- Every callback registered with native code (native log, stats, SDP observers, transformed frames, peer connection,
  data channel and media stream events, video renderer resize) is kept in a static field. They were temporary
  delegates made from method groups, which the GC could collect while native code still held their function pointers.

## [3.3.0-skgd.2] - 2026-11-18

The Windows x86_64 native plugin (`webrtc.dll`) is now built from this fork too, by the "Native plugin (Windows)"
workflow (run 44385332932, commit 9580104). Until now it was Unity's binary from 2025-09-16, without any fix made since.

### Fixed

- Windows: the player crashed (access violation in `I420Buffer::CropAndScaleFrom`) when a GPU readback failed while
  WebRTC was scaling that frame down, e.g. a viewer's copy sent smaller (`scaleResolutionDownBy`) or downscaled for CPU or
  bandwidth. The fix (`VideoFrameAdapter`, a failed readback drops the frame) was already in the source but not in the
  Windows binary.
- Windows now gets the 3.3.0-skgd.1 native fixes as well (ready frames only, larger pool, stats getters without
  `RTC_CHECK`).

## [3.3.0-skgd.1] - 2026-11-16

Skargard Labs build of 3.3.0. Only the Linux x86_64 native plugin was rebuilt; the other platforms' binaries are 3.3.0's.

### Fixed

- Vulkan (Linux): video tracks froze for good when the player ran below ~17 fps (headless with several cameras, or two
  players on one GPU). The encoder waited (60 ms) for the GPU to finish a frame's copy, but Unity's safe frame number only
  advances when the render thread runs the next batch event, which a blocked main or render thread could not do; the frame
  went to the encoder empty, it failed with no fallback codec, and a longer timeout only stalled the whole player.
  `UnityVideoTrackSource` now keeps the last 8 captured frames and sends the newest one the GPU has finished, checked
  without waiting (`IGraphicsDevice::IsSynced`, `GpuMemoryBufferInterface::IsReady`), and logs a warning whenever none is
  finished. The frame buffer pool grows from 20 to 72 buffers to hold them.
- Native stats getters returned through `RTC_CHECK` and aborted the process when a member held another type or no value;
  they now log an error and return an empty value.
- `RTCStats` getters threw `KeyNotFoundException` for a member the report doesn't have (e.g. `kind`); they now return the
  default value.
- One callback that threw on the main thread stopped every later WebRTC callback for good
  (`ExecutableUnitySynchronizationContext`): each callback's exception is now logged and the queue keeps running.

## [3.3.0] - 2026-10-21

### Added

- `RTCRtpSendParameters.degradationPreference` (`RTCDegradationPreference`): choose whether a video encoder keeps its resolution or its frame rate under load (Unity-Technologies/com.unity.webrtc#1007). WebRTC's default lowers the resolution, which suits camera video but not cubemap or 360° content.
- Documentation page "High resolutions": size limits per codec, the default bitrate, `degradationPreference`, and layouts for 360° and cubemap video.

### Changed

- Video tracks are no longer limited to 3840x2160 pixels (or 4096 per side on Windows and Linux) (Unity-Technologies/com.unity.webrtc#1087). `WebRTC.enableLimitTextureSize` now only rejects textures larger than `SystemInfo.maxTextureSize` and the minimum sizes some encoders need. An encoder that cannot encode a size (e.g. NVENC H.264 above 4096 per side or above H.264 level 5.2) fails to initialize with a log message, and WebRTC switches to the next negotiated codec.
- Video encodings without `maxBitrate` get a default based on the track size: 0.07 bits per pixel and frame at the encoding's `maxFramerate` (60 if unset), at most 100 Mbps, e.g. about 8.7 Mbps for 1080p60 and 35 Mbps for 4K60. libwebrtc's own default is 2.5 Mbps for everything above 960x540, which made high resolutions look blurry. The default applies only where it is higher than libwebrtc's, is set by `AddTrack`, `AddTransceiver`, `ReplaceTrack` and `SetParameters` with a null `maxBitrate`, and never replaces a bitrate set by the application.

## [3.2.1] - 2026-10-20

### Fixed

- Android and other Vulkan platforms: the plugin could pass an extension name twice to `vkCreateInstance`/`vkCreateDevice` (the names were merged by pointer instead of by string), which made Unity fail to initialize Vulkan on some devices, e.g. Adreno GPUs (Unity-Technologies/com.unity.webrtc#1120).
- NVIDIA hardware encoder: frames of one video track could appear in another track with the same resolution and format. Pooled frame buffers are no longer shared between tracks, and the encoder waits until its CUDA copy has read a buffer before returning it to the pool (Unity-Technologies/com.unity.webrtc#1125).
- `WebRTC.Update` threw a `NullReferenceException` when it resumed after the WebRTC context had been disposed, for example around an assembly reload or when quitting (Unity-Technologies/com.unity.webrtc#1123).
- NVIDIA hardware encoder: H.264 levels were chosen from the pixel count, so resolutions that are not multiples of 16 (e.g. 1922x1080) could get a level too low for them and the encoder failed with an invalid parameter. The level is now chosen from the frame size in macroblocks, including the per-dimension limit of the H.264 spec (Unity-Technologies/com.unity.webrtc#896).
- Native plugin: with Vulkan, every encoded video frame leaked a small `UnityVulkanImage` allocation describing the source texture. It is now freed once the copy is recorded.

## [3.2.0] - 2026-10-19

### Added

- GitHub Actions workflows that build libwebrtc M156 (branch-heads/8078) for Linux, Windows, macOS, iOS and Android with Chromium's libc++, and publish the packages to the release `libwebrtc-M156`.
- RTC stats fields added in libwebrtc M156, for example `networkSlice` (candidate), `fecBytesReceived`, `fecSsrc` and `rtxSsrc` (inbound-rtp), `encodingIndex`, `psnrSum` and `psnrMeasurements` (outbound-rtp) and `ccfbMessagesReceived` (transport).

### Changed

- Upgrade libwebrtc from M116 to M156 (branch-heads/8078) on all platforms. The native plugin is built as C++20 with Chromium's clang (clang-cl on Windows) against the libc++ that ships in the libwebrtc package, so building it locally now needs that clang instead of MSVC, Xcode's clang or the system clang; the build scripts download it.

### Fixed

- Native plugin: video capture stalled for up to 10 s once the frame buffer pool held 20 buffers, even when they were unused. The pool now reuses or releases unused buffers when it is full.
- Native plugin: Unity crashed with an access violation in `webrtc.dll` on the first video frame when the plugin had no graphics device, for example with Vulkan after the package was updated in a running Editor (the new plugin is loaded too late to hook Vulkan's device creation). Video tracks are now skipped instead; restart the Editor after updating the package.

## [3.1.0] - 2026-10-18

### Changed

- Download the prebuilt libwebrtc M116 from the fork's own `libwebrtc-M116` release (an unmodified mirror of Unity's `M116-20250805`), and verify its SHA-256 in every build script.
- Fork the package as `com.fdgs.webrtc`, based on the last Apache-2.0 release of `com.unity.webrtc`. The `Unity.WebRTC` namespace and assembly names are unchanged.
- Replace Unity's internal CI with GitHub Actions.
- Build the Windows native plugin in GitHub Actions (Visual Studio 2022, CUDA 12.9), and verify the SHA-256 of the downloaded prebuilt libwebrtc.
- Build the Linux native plugin in GitHub Actions (Ubuntu 22.04, clang 18, CUDA 12.9), and verify the SHA-256 of the downloaded prebuilt libwebrtc in CI and `build_plugin_linux.sh`.
- Build the macOS (universal arm64 + x86_64), iOS (arm64) and Android (arm64-v8a, x86_64) native plugins in GitHub Actions (Xcode 16 on `macos-15`, Android NDK r28c on Ubuntu 24.04), verifying the SHA-256 of the downloaded prebuilt libwebrtc and checking exports and 16 KB page alignment on Android.
- Native plugin: raise the minimum deployment targets to iOS 13.0 and macOS 11.0, the minimums supported by Unity 6 (current Xcode no longer supports iOS 10 and macOS 10.12). Removes the obsolete Xcode 11 version check, and skips the libc++ debug-mode shim (`libcxx/debug.cpp`) when the toolchain's libc++ no longer has the `<__debug>` header (Xcode 15.3 and newer).
- Native plugin: `build_plugin_ios.sh` no longer builds an unused simulator archive and does not code sign the framework (Xcode signs it when embedding it into the app). `build_plugin_android.sh` uses the `arm64-android` and `x86_64-android` CMake presets and is tested with NDK r28c; the Android presets now read the NDK path from `ANDROID_NDK`. The Android plugin is linked with `-z max-page-size=16384` explicitly.
- Update documentation, issue templates and package metadata for the fork.
- Run PlayMode tests in GitHub Actions with `-nographics`. Tests that need a graphics device are ignored there.
- Test only Unity 6000.3 on every push and pull request. The minimum supported version, Unity 6000.0, is tested by a weekly scheduled run, on release tags and on manual runs.
- Add a release workflow (Actions tab -> Release -> Run workflow) that builds all native plugins, commits them to a `release/v<version>` branch, runs the full test matrix there, and publishes the tag `v<version>` with a GitHub release and a package tarball.

### Fixed

- Samples: work in projects that use only the Input System package. After import, the Editor replaces the sample scenes' `StandaloneInputModule` with `InputSystemUIInputModule` (also available as **Tools > WebRTC Samples > Set Up Sample Scenes for This Project**), and the back button reads the Escape key through the Input System.
- Samples: objects no longer render pink with URP or HDRP. After import, the Editor replaces the built-in default material in the sample scenes with the active render pipeline's default material. This also works with Enter Play Mode Options that disable scene reload.
- Samples: the sample scenes no longer need to be added to the build profile's scene list to run in the Editor. For player builds, add them with **Tools > WebRTC Samples > Add Sample Scenes to Build Profile**.
- `WebRTC.Update` never submitted video track textures when Unity runs with `-batchmode`, because `WaitForEndOfFrame` is not resumed there. It now waits for the next frame in batch mode.
- Unity crashed when running with `-nographics`: `WebRTC.SetGraphicsSyncTimeout` now does nothing without a graphics device, and creating a `VideoStreamTrack` throws `NotSupportedException`.
- Native plugin: build on Linux with current toolchains (no hardcoded `clang-11`/`lld-11`; glad uses `find_package(Python3)` instead of the removed `FindPythonInterp`).
- `PluginTest.CheckPluginImportSettings` looked up plugins under a hardcoded `Packages/com.unity.webrtc` path.
- Native plugin: build with Visual Studio 2026, CUDA 13 and CMake 4 (missing `<chrono>` includes, new `cuCtxCreate` signature, googletest 1.15.2). Adds `x64-windows-vs2026` CMake presets.
- Native plugin: on Linux without a usable GPU (e.g. xvfb with Mesa llvmpipe), failing to create an OpenGL/GLX or EGL context on a worker thread no longer aborts Unity with "terminate called without an active exception". The failure is logged and the frame operation is skipped.
- Native plugin: `SetGraphicsSyncTimeout` crashed when Unity runs without a graphics device (`-nographics`).
- Native plugin: update the Unity native plugin API headers to Unity 6000.3. OpenGL ES 2.0 (`kUnityGfxRendererOpenGLES20`), which Unity 6 removed, is no longer handled. Ported from upstream branch `fix/update-plugin-headers-6000.3` (Kazuki Matsumoto).
- Native plugin: the video encoder crashed when reading a GPU frame back to the CPU failed (e.g. a `WaitSync` timeout). The frame is now dropped with a warning. Ported from upstream branch `fix/crash-encoder-kleptine` (John Austin).
- Native plugin: on platforms without CUDA, `GpuMemoryBufferFromUnity` no longer copies every frame into an extra GPU texture that only NvCodec uses. Vulkan `AccessTexture` failures and `WaitSync` timeouts are now logged. Ported from upstream branch `fix/crash-av1-encoder` (Kazuki Matsumoto); its libvpx/libaom encoder patches need a libwebrtc rebuild and are not included.

## [3.0.0] - 2025-09-12

### Changed

- Update minimum Unity version.
- Upgrade libwebrtc to support 16kb pagesizes for Android.

## [3.0.0-pre.8] - 2024-12-12

### Changed

- doc: improve the API doc of CameraExtension 
- doc: improve the API doc of RTCSessionDescription
- doc: improve the API doc of RTCDataChannel
- doc: Improve the API doc of RTCConfiguration
- doc: Improve the API doc of RTCRtpEncodingParameters
- doc: Improve the API doc of RTCRtpSender
- doc: Improve the API doc of RTCRtpTransceiver
- doc: Improve the API doc of WebRTC
- doc: Improve the API doc of AudioStreamTrack
- doc: Improve the API doc of VideoStreamTrack
- doc: Improve the API doc of MediaStreamTrack
- doc: Improve the API doc of MediaStream
- doc: Improve the API doc of RTCPeerConnection
- doc: Improve the API doc of RTCIceServer


## [3.0.0-pre.7] - 2023-10-20

### Added

- Add **Android x86_64** support experimentally.
- Add an property `.CanTrickleIceCandidates` in `RTCPeerConnection` class.
- Add an configurable logger in `WebRTC` class.
- Support scale resolution for NVIDIA H.264 codec.
- Support simulcast for NVIDIA H.264 codec.
- Add an property `SyncApplicationFramerate` in `RTCRtpSender` class to improve latency of video streaming.

### Changed

- Upgrade libwebrtc [M116](https://groups.google.com/g/discuss-webrtc/c/bEsO8Lz7psE).
- Change Android API minimum level to **23** because the API level **22** is obsoleted on Unity2020.3 LTS.
- Add `RTCDataChannel.onError` event.
- Change a constructor of `VideoStreamTrack` to make simple to flip video texture.

### Fixed

- Fix an issue when setting a scale factor of video encoding to a fractional scaling ratio.
- Fix an occasional crash issue when using hardware encoder with D3D11 graphic device.
- Fix an crash when `nvEncodeAPI64.dll` is not found on Windows.
- Optimize audio sampling when using mute.

## [3.0.0-pre.6] - 2023-07-16

### Added

- Add `AudioStreamTrack.onReceived` delegate which fetch audio buffers from other peers.

### Changed

- Upgrade libwebrtc [M112](https://groups.google.com/g/discuss-webrtc/c/V-XFau9W9gY).

### Fixed 

- Improve video encoding performance for DX11/DX12 which decrease the loads on the rendering thread.
- Fix a runtime error when replacing track with NvCodec.
-  Support calling `AudioStreamTrack.SetData` on worker thread 
- Fix an issue in a **VideoReceive** sample scene which a video streaming doesn't work from camera device on Android since Unity 2022.1.

### Removed

- Remove Obsolete methods in **WebRTC** class. 
  - `WebRTC.Initialize`
  - `WebRTC.Dispose`

- Remove Obsolete methods in **RTCConfiguration** class. 
  - `RTCConfiguration.enableDtlsSrtp`

## [3.0.0-pre.5] - 2023-04-28

### Added

- Add Encoded Transform API.
- Add `RTCRtpReceiver.GetContributingSources` method.
- Add **Metadata** and **Encrypt** into package sample.

### Changed

- Upgrade NVIDIA Codec SDK 12.0.
- Change to send SPS and PPS when using the encoder of NVIDIA video codec.

### Fixed

- Fix unhandled NVENCException's occurring during initialization & reconfigure calls when using NVIDIA video codec.
- Fix crash on dedicated Linux Server.
- Fix a performance issue of video streaming with Unity 2022.2

## [3.0.0-pre.4] - 2023-01-28

### Fixed

- Fix KeyNotFoundException in `RTCPeerConnection` when firing the callback after disposing the its instance.
- Fix crash when streaming high resolution video on Android device.
- Fix memory leak on macOS/iOS when streaming high resolution video.

## [3.0.0-pre.3] - 2022-12-16

### Fixed

- Fix the crash when launching Unity Editor on a command line with `-nographics` option.

## [3.0.0-pre.2] - 2022-12-09

### Changed

- Upgrade libwebrtc [M107](https://groups.google.com/g/discuss-webrtc/c/StVFkKuSRc8).
- Change that invoking initialization process automatically just after launching Unity Editor.
- Obsolete `WebRTC.Initialize` and `WebRTC.Initialize`.

### Fixed

- Fix not displaying profiling result of encoding thread on Unity Profiler on macOS.
- Fix stopping at first received frame for seconds when using H264 codec.
- Fix the crash when streaming video which resolution is small on macOS Apple Silicon.
- Fix the freeze when using over WQHD (2560×1440) resolution on Ubuntu 20.04.

### Removed

- Finish Bitcode support.
- Finish Unity 2019.4 support.

## [3.0.0-pre.1] - 2022-10-28

### Changed

- Add `AudioStreamTrack` constructor to set `AudioListener`.
- Change `WebRTC.Initialize` method to not throw exception when using OpenGL Core on Windows or macOS.
- Remove dependency *libc++.so.1* in Linux native plugin

### Fixed

- Fix `SetRemoteDescription` and `SetLocalDescription` method of `RTCPeerConnection` class to work correct when calling multiple at the same time.

## [2.4.0-exp.11] - 2022-09-28

### Changed

- Add **ValidationExceptions.json** to suppress warnings about the package validation.
- Stop to use flip shader so that removing `Resources` folder.
- Change parameter of `VideoStraamTrack.CaptureStreamTrack` method.

### Fixed

- Fix a bug when calling `GetStats` method multiple times at the same time.

## [2.4.0-exp.10] - 2022-08-09

### Fixed

- Fix crash when streaming video between different platforms.

## [2.4.0-exp.9] - 2022-08-01

### Fixed

- Fix the crash bug on Android devices like pixel4a when using Vulkan.

## [2.4.0-exp.8] - 2022-07-08

### Added

- Supported video encoding framerate control.
- Added the items in Profiler Window to show the CPU loads of video encoding/decoding thread.
- Add a new sample "ReplaceTrack" to demonstrate `RTCRtpSender.ReplaceTrack` method.

### Changed

- Changed arguments of `RTCPeerConnection.AddTransceiver` method to pass initial information of `RTCRtpTransceiver` when instanting it.

### Fixed 

- Fixed the crash because of the old version of NVIDIA graphics driver.
- Fixed the issue when garbage collected but the finalizer hasn't been called.
- Improved performance of video streaming when using Vulkan graphics API.

## [2.4.0-exp.7] - 2022-05-20

### Added

- Supported Unity 2021.3 LTS.
- Added clang-format file.
- Added CMakePresets.json file.
- Supported NVIDIA decoder for H264 codec.
- Added the codec selection option and video resolution option in the menu scene.

### Changed

- Moved CPU loads of the color conversion from the rendering thread to the worker thread.
- Upgraded NVIDIA Codec SDK 11.0.

### Fixed

- Removed unnecessary dependencies of the native plugin on Linux.

### Removed

- Removed an argument `EncoderType` for `WebRTC.Initialize` method.
- Removed `WebRTC.HardwareEncoderSupport` method.

## [2.4.0-exp.6] - 2022-02-24

### Fixed

- Fixed a crash bug where disposing `AudioStreamTrack` on a receiver side.

## [2.4.0-exp.5] - 2022-02-02

### Added

- Added the ability to execute pending native tasks manually from the main thread.
- Added support for sending basic native collections (`NativeArray<T>`, `NativeSlice<T>` and `NativeArray<T>.ReadOnly`) to `RTCDataChannel`.
- Added a property `RTCRtpTransceiver.Mid`.
- Added an argument `enableNativeLog` for `WebRTC.Initialize` method.
- Added "E2ELatency" scene in the sample.
- Added a constuctor without arguments in `AudioStreamTrack` class.

### Changed

- Upgraded libwebrtc [M92](https://groups.google.com/g/discuss-webrtc/c/hks5zneZJbo).
- Changed compiler for native plugin on Windows (MSVC to Clang).
- Changed to use `OnAudioFilterRead` method in `MonoBehaviour` for audio rendering.
- Changed resizing texture dynamically on receiver side when using a property `scaleResolutionDownBy` in `RTCRtpEncodingParameters` class.
- Changed the exception type `ObjectDisposedException` when accessing instance after call Dispose method. 

### Fixed

- Fixed a crash bug where initializing video streaming on Unity Editor on Apple Silicon.
- Fixed a crash bug where configuring OpenGL Core as a graphics API on Unity Editor on windows.
- Fixed a bug that sending stereo audio produces mono clip on some peers.
- Fixed a crach bug where using Full HD resolution with HWA enabled on macOS(Intel).
- Fixed a crash bug where using Full HD resolution with HWA enabled on Windows.

### Removed

- Removed iOS Simulator (x86_64) support for make simple building process for iOS.

## [2.4.0-exp.4] - 2021-08-19

### Added

- mac M1 architecture native support
- Audio stream rendering support
- Add two scenes ("Audio" and "MultiAudioReceive") into the package sample
- Add `RTCAudioSourceStats` and `VideoSourceStats` class

### Changed

- Add the audio waveform graph to "MultiplePeerConnections" scene in the sample

### Fixed

- Fix the crash on Windows with Vulkan API on the "VideoReceive" sample
- Fix the crash when calling `WebRTC.Initialize` twice
- Fix the error in the build process on `Unity2021.2`

## [2.4.0-exp.3] - 2021-06-08

### Changed

- Add options of the incoming video in "VideoReceive" sample to test video capture modules on the device

### Fixed

- Fix the validation for the color space of the incoming video
- Fix the crash when accessing the property `RTCRtpSender.Track`

## [2.4.0-exp.2] - 2021-05-21

### Fixed

- Fix the color space of the RenderTexture for streaming when using Vulkan API
- Fix sample scenes
- Add a short version string to info.plist of ios framework

### Changed

- Add the validation of the streaming texture size on Android
- Add the validation of the  streaming when using NvCodec
- Use the software video decoder when disabling hardware acceleration

## [2.4.0-exp.1] - 2021-04-23

### Added

- Android ARM64 platform support
- Added a sample scene "Menu" which developers can go back and forth between sample scenes
- Added a sample scene "PerfectNegotiation"
- Added the software encoder on Linux support when using OpenGL Core graphics API
- Added the `RestartIce` method to the `RTCPeerConnection` class
- Added the `Streams` property to the `RTCRtpReceiver` class

### Changed

- Unity 2020.3 support
- Upgrade libwebrtc [m89](https://groups.google.com/g/discuss-webrtc/c/Zrsn2hi8FV0/m/KIbn0EZPBQAJ)
- Changed the argument type of the `RTCPeerConnection.CreateOffer` method and the `RTCPeerConnection.CreateAnswer` method

### Fixed

- Fixed crash for accessing properties of `RTCDataChannel` instance
- Fixed crash when using the invalid graphics format to stream video on macOS

## [2.3.3-preview] - 2021-02-26

### Added

- Added `OnConnectionStateChange` event to the `RTCPeerConnection` class

### Fixed

- Fixed a crash bug that occurs when accessing `MediaStreamTrack` properties after disposing of `RTCPeerConnection`

## [2.3.2-preview] - 2021-02-12

### Changed

- Changed `Audio.CaptureStream` method to allow setting of audio track label.

### Fixed

- Fixed memory leaks in native code.
- Fixed a crash bug when access an instance after disposed of it.
- Fixed `MediaStream.GetVideoStreamTrack` method and `MediaStream.GetVideoStreamTrack` method to return a correct value.
- Fixed `RTCRtpTransceiver.Receiver` property and `RTCRtpTransceiver.Sender` property to return a correct value.

## [2.3.1-preview] - 2021-01-07

### Fixed

- Fixed `RTCIceCandidate.candidate` property in order to return a correct SDP formatted string.

## [2.3.0-preview] - 2020-12-28

### Added

- Supported iOS platform
- Supported H.264 HW decoder (VideoToolbox) on macOS
- Added `GetCapabilities` method to the `RTCRtpSender` class and the `RTCRtpReceiver` class
- Added `SetCodecPreferences` method to the `RTCRtpTransceiver` class
- Added two samples ("ChangeCodecs", "TrickleIce")
- Added properties to the `RTCIceCandidate` class
- Added properties tp the `RTCDataChannelInit` class

### Changed

- Changed `RTCIceCandidate` type from `struct` to `class`
- Changed `RTCIceCandidateInit` type from `struct` to `class`
- Changed `RTCDataChannelInit` type from `struct` to `class`
- Changed argumments of the `RTCPeerConnection.AddIceCandidate` method
```csharp
// old
public void AddIceCandidate(ref RTCIceCandidate candidate);
// new
public bool AddIceCandidate(RTCIceCandidate candidate);
```

- Changed arguments of the `RTCPeerConnection.CreateDataChannel` method
```csharp
// old
public RTCDataChannel CreateDataChannel(string label, ref RTCDataChannelInit options);
// new
public RTCDataChannel CreateDataChannel(string label RTCDataChannelInit options = null);
```

## [2.2.1-preview] - 2020-11-13

### Added

- Added a "Bandwidth" sample

### Fixed

- Fixed the receiver of video streaming with Vulkan API
- Fixed a crash bug when the application ended using Vulkan API
- Fixed a crash bug of the standalone build using Vulkan API
- Fixed bugs that occur on Linux not installed NVIDIA driver
- Fixed a bug of the "VideoReceive" sample

## [2.2.0-preview] - 2020-10-26

### Added

- Software decoder support
- Hardware encoder (VideoToolbox) support on macOS
- Vulkan API support on Linux and Windows
- Linux IL2CPP support
- Add WebRTC samples ("MultiplePeerConnections", "MultiVideoReceive", "MungeSDP", "VideoReceive")

### Changed

- Upgrade libwebrtc m85
- Upgrade NVIDIA Codec SDK 9.1
- Changed `RTCPeerConnection` behaviour to throw exceptions when pass invalid arguments to `SetLocalDescription`, `SetRemoteDescription`

## [2.1.3-preview] - 2020-09-28

### Changed

- Add "minBitrate" parameter to `RTCRtpEncodingParameters` class.

## [2.1.2-preview] - 2020-09-14

### Changed

- Erase Japanese documentation due to migrating to internal translation system.

## [2.1.1-preview] - 2020-09-11

### Fixed

- Fixed an issue where the `RTCRtpSender.SetParameters` API did not work properly
- Removed ZWSP(zero-width-space) in C# code

## [2.1.0-preview] - 2020-08-24

### Added

- Added statistics window in Unity editor to allow checking the operation of WebRTC
- Added `RTCPeerConnection.GetStats` API which collect statistics of WebRTC
- Added `RTCRtpSender.SetParameters` and `RTCRtpSender.GetParameters` to adjustment streaming video quality
- Added `RTCDataChannel.ReadyState` which shows the state of the channel

### Fixed

- Fixed a issue which video stream remains with bad quality after a short network degradation

## [2.0.5-preview] - 2020-07-30

### Fixed

- Upgrade libwebrtc m84 to fix security issue (https://bugs.chromium.org/p/project-zero/issues/detail?id=2034)

## [2.0.4-preview] - 2020-07-10

### Fixed

- Fix a crash bug when dispose a video track

## [2.0.3-preview] - 2020-06-05

### Fixed

- Fix the memory leak when using DirectX12

## [2.0.2-preview] - 2020-05-14

### Fixed

- Fix the crash when using the incorrect parameter to as the argument of `RTCDataChannel` constructor
- Fix the crash when initializing the hardware encoder failed
- Fix the editor freeze bug when recompiling scripts
- Fixed documents

## [2.0.1-preview] - 2020-05-01

### Fixed

- Fixed versioning issue

## [2.0.0-preview] - 2020-04-30

### Added

- Multi camera support
- DirectX 12 API support
- Published VideoStreamTrack API
- Published AudioStreamTrack API

## [1.1.2-preview] - 2020-03-19

### Fixed

- Fix OpenGL color order

## [1.1.1-preview] - 2020-02-28

### Fixed

- Fix DLL import error

## [1.1.0-preview] - 2020-02-25

### Added

- IL2CPP support
- Linux OpenGL hardware encoder support
- Mac OS Metal software encoder support
- Windows DirectX11 software encoder support

### Changed

- Changed `Audio.Update` method to public

## [1.0.1-preview] - 2019-09-22

### Fixed

- Fixed documents

## [1.0.0-preview] - 2019-08-22

### Added

- Added tooltips

### Changed

- Renamed sample folders

## [0.2.0-preview] - 2019-07-30

### Changed

- Output logs when NVCodec failed to initialize

## [0.1.0-preview] - 2019-07-02

- Initial Release
