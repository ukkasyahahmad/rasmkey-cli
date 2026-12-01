# RasmKey

RasmKey is a system input method for writing standard Arabic on a Latin QWERTY keyboard. It is designed for macOS, Linux, and Windows.

- Type all 28 Arabic letters with the alphabet keys and Shift.
- Add short vowels, shadda, and sukun with Shift+A/I/U/E/O.
- Compose stacked harakat and enter tanwin directly.
- Get imla’ assistance for hamzah and the alif that can accompany fathatain.

See [the specification](spec.md) for the keymap, behavior, and platform plan.

## Install from your terminal

Choose your OS and run its command. The script downloads and installs the matching package from the [latest RasmKey release](https://github.com/ukkasyahahmad/rasmkey-cli/releases/latest).

### macOS 13+ and Ubuntu 24.04

Run this in Terminal. The script detects macOS or Ubuntu and selects the package for your CPU. Approve the administrator prompt to install the input method.

```sh
rasmkey_installer=$(curl -fsSL https://github.com/ukkasyahahmad/rasmkey-cli/releases/latest/download/install.sh) && bash -c "$rasmkey_installer"
```

- **macOS (Apple Silicon or Intel).** Select **RasmKey** from the input menu. If it is missing, sign out and back in, then add it in **System Settings → Keyboard → Text Input → Edit**.
- **Ubuntu (GNOME with IBus, x64 or arm64).** Sign out and back in, then add **RasmKey** under Arabic in **Settings → Keyboard → Input Sources**.

### Windows x64

Open **PowerShell** as administrator and paste this command.

```powershell
& {
    $scriptPath = Join-Path $env:TEMP ("rasmkey-" + [guid]::NewGuid() + ".ps1")
    try {
        Invoke-WebRequest -UseBasicParsing 'https://github.com/ukkasyahahmad/rasmkey-cli/releases/latest/download/install.ps1' -OutFile $scriptPath -ErrorAction Stop
        Unblock-File -LiteralPath $scriptPath -ErrorAction Stop
        powershell.exe -NoProfile -ExecutionPolicy RemoteSigned -File $scriptPath
    } finally {
        Remove-Item -LiteralPath $scriptPath -ErrorAction SilentlyContinue
    }
}
```

Select **RasmKey** with **Windows+Space**. If it is missing, add it under **Arabic (Saudi Arabia)** in language settings.

With RasmKey selected, type `slam` in any text field to get `سلام`.

## Keyboard simulator

Install a package that includes the simulator, open a new terminal in any folder, and run:

```sh
rasmkeysim
```

The offline demo opens in your default browser. Click a key or press it on your keyboard to highlight its position and see its Arabic output. Try Shift+S for ش. The simulator is included starting with v0.1.1.

## Development packages

For builds between releases, download a package from a successful [CI run](https://github.com/ukkasyahahmad/rasmkey-cli/actions/workflows/ci.yml).

### macOS

Open the `.pkg` in Installer. It places RasmKey in the system Input Methods folder and requests input-source registration for the current desktop session. If the input source is still missing, sign out and back in, then add **RasmKey** in **System Settings → Keyboard → Text Input → Edit**. Select it and type `slam` in Notes for `سلام`.

CI builds use ad-hoc application signing, so Gatekeeper may block the preview. Normal public distribution requires Developer ID signing for the app and installer and an Apple notarization ticket. The build script accepts `RASMKEY_MAC_APPLICATION_IDENTITY`, `RASMKEY_MAC_INSTALLER_IDENTITY`, and `RASMKEY_MAC_NOTARY_PROFILE` together for distribution packaging. [Apple on app verification](https://support.apple.com/en-us/102445) · [Apple notarization](https://developer.apple.com/documentation/security/notarizing-macos-software-before-distribution)

### Linux

Install the downloaded package with `sudo apt install ./rasmkey_0.1.1_amd64.deb` on x64 or use the matching arm64 file. Sign out and back in so IBus discovers the component. Add **RasmKey** under Arabic in **Settings → Keyboard → Input Sources**.

### Windows

Extract the preview and run `install.ps1` from an elevated x64 PowerShell. The script installs and registers the TSF DLL. Add **RasmKey** under **Arabic (Saudi Arabia)** in language settings if it is missing from the input menu. The same script accepts `-Uninstall`. This is an unsigned development build for TSF testing. Public distribution requires Authenticode signing and desktop compatibility testing. [Microsoft IME requirements](https://learn.microsoft.com/en-us/windows/apps/develop/input/input-method-editors)

## Development

The [C11 engine](engine/) handles the keymap, word composition, and spelling. The native adapters use Swift with InputMethodKit on macOS, C with IBus on Ubuntu, and C++ with TSF on Windows.

Build and test the engine with a C compiler and CMake.

```sh
cmake -S engine -B build/engine
cmake --build build/engine --config Release
ctest --test-dir build/engine --build-config Release --output-on-failure
```

GitHub Actions runs the same typing tests on all three operating systems and builds the [native packages](platforms/). See [LICENSE](LICENSE) for the MIT license and [brand assets](assets/brand) for the logo and app icon.
