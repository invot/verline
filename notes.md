Built automatically from `c3804ae` on `main`: initial commit

- **verline-*-windows-x64-setup.exe**: installs the Windows standalone app and `verline.vst3` into `C:\\Program Files\\Common Files\\VST3`.
- **verline-*-vst3-windows-x64.zip**: the Windows VST3 bundle on its own; unzip into `C:\\Program Files\\Common Files\\VST3`, then rescan in your DAW.
- **verline-macOS.zip** contains the VST3, Audio Unit, and standalone app.
- **verline-vst3-macos.zip**: the macOS VST3; unzip into `~/Library/Audio/Plug-Ins/VST3`.
- **verline-au-macos.zip**: the macOS AU (Audio Unit) for Logic and GarageBand; unzip into `~/Library/Audio/Plug-Ins/Components`.
- **verline-standalone-macos.zip**: the macOS standalone app on its own.

The macOS bundles are universal (Apple Silicon and Intel) and ad-hoc signed, not notarised: if macOS blocks one, allow it in System Settings -> Privacy & Security.

This release is replaced on every push to `main`.
