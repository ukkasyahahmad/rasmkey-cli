# RasmKey product and technical specification

RasmKey is a system input method for writing standard Arabic on a Latin QWERTY keyboard. It sends Arabic text to the active application on macOS, Linux, and Windows. Writers can switch between RasmKey and their usual keyboard from the operating system's input menu or keyboard shortcut. The first version serves writers who need precise spelling and diacritics for standard Arabic.

## System integration

| Platform | Input menu | Built-in shortcut |
| --- | --- | --- |
| macOS | Select RasmKey from the input menu in the menu bar. | `Control+Space` switches to the previous input source. |
| Linux (GNOME with IBus) | Select RasmKey from the input menu in the top bar. | `Super+Space` switches to the next input source. |
| Windows | Select RasmKey from the input menu near the clock in the taskbar. | `Windows+Space` cycles through installed input sources. |

The operating system owns input-source switching. RasmKey types into the current app while its input source is active, including when its configuration window is closed. Keep ordinary system and application shortcuts available. Host applications retain control of paragraph direction, cursor movement and selection outside the active composition. [GNOME input sources](https://help.gnome.org/gnome-help/keyboard-layouts.html) · [Apple input sources](https://support.apple.com/en-gb/guide/mac-help/-mchlp1406/mac) · [Microsoft input layouts](https://support.microsoft.com/en-us/windows/hardware/input-devices/manage-the-language-and-keyboard-input-layout-settings-in-windows)

## Phonetic QWERTY layout

Letters appear as each key is pressed. The same QWERTY positions and Shift mappings apply on all platforms. All 28 Arabic letters are available from A–Z with or without Shift. Additional forms of alif, hamzah, and common spelling variants have dedicated keys.

### Base layer

| Top row | Home row | Bottom row |
| --- | --- | --- |
| `q` → `ق` | `a` → `ا` | `z` → `ز` |
| `w` → `و` | `s` → `س` | `x` → `ء` |
| `e` → `إ` | `d` → `د` | `c` → `ص` |
| `r` → `ر` | `f` → `ف` | `v` → `ع` |
| `t` → `ت` | `g` → `غ` | `b` → `ب` |
| `y` → `ي` | `h` → `ه` | `n` → `ن` |
| `u` → `ؤ` | `j` → `ج` | `m` → `م` |
| `i` → `ئ` | `k` → `ك` | |
| `o` → `ة` | `l` → `ل` | |
| `p` → `ط` | | |

The base vowel keys give alif (`a` → `ا`), alif with hamzah below (`e` → `إ`), ya with hamzah (`i` → `ئ`), waw with hamzah (`u` → `ؤ`), and ta marbuta (`o` → `ة`). Waw (`w` → `و`) and ya (`y` → `ي`) stay on their own keys. The proposed position for ain is `v` so it stays within A–Z. Check that position with real writing during the prototype.

### Shift layer

| Shortcut | Output | Role |
| --- | --- | --- |
| `Shift+A` | `◌َ` | Fathah |
| `Shift+I` | `◌ِ` | Kasrah |
| `Shift+U` | `◌ُ` | Dammah |
| `Shift+E` | `◌ّ` | Shadda (tasydid) |
| `Shift+O` | `◌ْ` | Sukun |
| `Shift+T` | `ث` | Tha |
| `Shift+S` | `ش` | Shin |
| `Shift+D` | `ذ` | Dhal |
| `Shift+H` | `ح` | Ḥa |
| `Shift+K` | `خ` | Kha |
| `Shift+C` | `ض` | Dad |
| `Shift+P` | `ظ` | Za |
| `Shift+Y` | `ى` | Alif maqsurah |
| `Shift+X` | `أ` | Alif with hamzah above |

### Option and AltGr layer

| macOS | Linux and Windows | Output | Role |
| --- | --- | --- | --- |
| `Option+A` | `AltGr+A` | `◌ً` | Fathatain |
| `Option+I` | `AltGr+I` | `◌ٍ` | Kasratain |
| `Option+U` | `AltGr+U` | `◌ٌ` | Dammatain |
| `Option+X` | `AltGr+X` | `آ` | Alif with maddah |

The dotted circle illustrates where a mark attaches. Input inserts the combining mark on the active letter. Each tanwin has its own shortcut.

### Punctuation and numbers

| Key as shown on a US QWERTY layout | Output |
| --- | --- |
| `?` | `؟` |
| `,` | `،` |
| `;` | `؛` |
| `0–9` | `0–9` |

Keep the Latin digits as the default. Arabic-Indic digits (`٠–٩`), the Arabic decimal separator (`٫`), and tatweel (`ـ`) are follow-up additions. Confirm the fallback for unmapped modifier combinations during platform integration. Check Caps Lock and keyboards where AltGr is reported alongside Ctrl and Alt.

### Typing examples

| Keys in order | Result |
| --- | --- |
| `s l a m` | `سلام` |
| `v r b y o` | `عربية` |
| `s u a l` | `سؤال` |
| `k Shift+I t Shift+A a b Shift+U` | `كِتَابُ` |

Spaces inside a key sequence separate keystrokes. A real space is written as `Space`.

## Diacritic behavior

Type the base letter first. Press each desired mark once. The current letter can carry shadda and a vowel or tanwin together. Fathah, kasrah, dammah, sukun, and the three tanwin marks share one slot. Choosing another mark from that group replaces the active one while preserving shadda.

- Pressing the same mark twice produces one mark.
- Pressing `b` → `Shift+E` → `Shift+A` or `b` → `Shift+A` → `Shift+E` produces the same text, `بَّ`. Store marks in a consistent Unicode order.
- Pressing `Shift+I` on `بَّ` replaces fathah with kasrah, producing `بِّ`.
- During active composition, Backspace removes the most recently applied mark still present, then the remaining mark, then the base letter. If shadda was applied before fathah, the sequence is `بَّ` → `بّ` → `ب` → empty.
- After text is committed, normal document editing stays with the host app.

## Imla’ assistance

The typing layer gives writers literal access to every mapped character. Imla’ assistance works on the active word when the writer presses `Space`. Apply the resulting word and keep the typed space. The first version covers hamzah spelling and the alif that can accompany fathatain.

### Hamzah spelling

`x` enters the generic hamzah `ء`. The assisted spelling can choose `ء`, `أ`, `إ`, `ؤ`, `ئ`, or `آ` based on the word. Use spelling rules where the relevant diacritics are present and a local lexicon where the draft is unvowelled. Any suggested spelling must respect manually entered diacritics and explicit hamzah forms. [King Salman Global Academy for Arabic Language guidance on medial hamzah](https://almustashar.ksaa.gov.sa/bank/4223)

| Draft input | Word after Space | Behavior |
| --- | --- | --- |
| `b x r` → `بءر` | `بئر` | The lexicon supplies a clear match. |
| `s x a l` → `سءال` | `سؤال` | The lexicon supplies a clear match. |
| `s u a l` → `سؤال` | `سؤال` | The explicitly typed `ؤ` is preserved. |

Apply a correction automatically when the rules or lexicon give a clear result. When multiple spellings are plausible, offer candidates and preserve the typed draft unless the writer selects a candidate. Keep the draft when there is no reliable match. Provide a single undo action that restores the original spelling after an automatic correction.

### Alif with fathatain

The fathatain shortcut adds `ً` to the active letter. On `Space`, supply an alif when the spelling calls for one and keep the mark on the preceding letter. For example, `كتابً` becomes `كتابًا`. Preserve `رحمةً` after ta marbuta and `سماءً` when the final hamzah follows alif. Honor a final alif supplied by the writer, including alif maqsurah where applicable. Special hamzah endings require their own spelling rules and test cases. [King Saud University Arabic guide](https://faculty.ksu.edu.sa/sites/default/files/dlyl_llg_lrby.pdf) · [King Salman Global Academy on fathatain placement](https://almustashar.ksaa.gov.sa/bank/1518)

## Architecture

A shared C11 engine gives all platforms the same keymap, mark handling, and spelling rules. Native adapters connect the engine to each operating system's text input and candidate APIs.

| Component | Implementation | Responsibility |
| --- | --- | --- |
| Shared typing engine | C11 library | One keymap, Unicode text handling, active letter and word state, mark history, imla’ rules, local lexicon lookup, and candidate generation. |
| macOS input method | Swift and InputMethodKit | Register the input source, translate keyboard events, present marked text and candidates, and commit text to the current client. |
| Linux input method | C and IBus for GNOME | Register an Arabic input source, translate key events, and send preedit text, candidates, and commits to the current client. |
| Windows input method | C++ and Text Services Framework (TSF) | Register the language profile, translate keyboard events, manage TSF composition and candidates, and commit text to the current client. |
| Engine interface | C header | Pass input events to the engine and return text edits and candidates to the adapters. |

Each text input session has its own engine state. The adapters translate key positions and modifiers into shared events, and translate the resulting edits and candidates back into the host's text APIs. Keep spelling logic and layout data in the shared engine so one set of test cases defines parity. [Apple InputMethodKit](https://developer.apple.com/documentation/inputmethodkit) · [IBusEngine](https://ibus.github.io/docs/ibus-1.5/IBusEngine.html) · [Microsoft TSF](https://learn.microsoft.com/en-us/windows/win32/tsf/text-services-framework) · [Microsoft C++ IME sample](https://github.com/microsoft/Windows-classic-samples/tree/main/Samples/IME)

## Development and verification

GitHub Actions builds and tests the C engine on macOS, Linux, and Windows. Native build jobs produce downloadable packages, and tagged builds publish the CLI installers and packages to GitHub Releases. Desktop checks cover installation, input-source switching, and typing in target applications.

The macOS installer deploys and attempts to register the input method from the logged-in session. The Linux target starts with IBus on Ubuntu/GNOME and a Wayland desktop session. The Windows preview targets x64 desktop text clients. Public distribution requires Developer ID signing and notarization on macOS, Authenticode signing on Windows, and an interactive desktop verification pass on each supported platform. Fcitx 5 is a possible follow-up for additional Linux desktops.

## First prototype and release checks

1. Verify the base and Shift layers cover all 28 letters and the mapped spelling variants. Check the full keymap and typing examples against the shared engine.
2. Verify identical output for both orders of shadda and vowel, vowel replacement, duplicate suppression, all three tanwin shortcuts, and mark-by-mark Backspace.
3. Verify imla’ for a clear match, an ambiguous match, an unknown word, an explicit hamzah form, undo, and words with and without an added fathatain alif.
4. Install and select RasmKey as a native input source on each OS. Verify switching back to Latin, app shortcuts, and composition in a native editor, a browser text field, and an office editor such as Word or LibreOffice.
5. Write Arabic with and without diacritics, including a paragraph with Latin text, Arabic punctuation, and digits. Check that moving focus, switching input sources, and editing around committed text preserve the writer's input. Use this trial to judge key comfort before finalizing the layout.
