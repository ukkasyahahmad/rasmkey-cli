import AppKit
import Carbon
import InputMethodKit

private let currentInsertion = NSRange(location: NSNotFound, length: NSNotFound)

private let letterKeys: [Int: Unicode.Scalar] = [
    kVK_ANSI_A: "a", kVK_ANSI_B: "b", kVK_ANSI_C: "c", kVK_ANSI_D: "d",
    kVK_ANSI_E: "e", kVK_ANSI_F: "f", kVK_ANSI_G: "g", kVK_ANSI_H: "h",
    kVK_ANSI_I: "i", kVK_ANSI_J: "j", kVK_ANSI_K: "k", kVK_ANSI_L: "l",
    kVK_ANSI_M: "m", kVK_ANSI_N: "n", kVK_ANSI_O: "o", kVK_ANSI_P: "p",
    kVK_ANSI_Q: "q", kVK_ANSI_R: "r", kVK_ANSI_S: "s", kVK_ANSI_T: "t",
    kVK_ANSI_U: "u", kVK_ANSI_V: "v", kVK_ANSI_W: "w", kVK_ANSI_X: "x",
    kVK_ANSI_Y: "y", kVK_ANSI_Z: "z",
    kVK_ANSI_Comma: ",", kVK_ANSI_Semicolon: ";", kVK_ANSI_Slash: "/",
]

@objc(RasmKeyInputController)
final class RasmKeyInputController: IMKInputController {
    private let session = rasmkey_session_new()
    private var suggestions: [String] = []
    private var correction: Correction?
    private lazy var panel = IMKCandidates(
        server: server(), panelType: kIMKSingleColumnScrollingCandidatePanel
    )

    deinit {
        rasmkey_session_free(session)
    }

    override func handle(_ event: NSEvent!, client sender: Any!) -> Bool {
        guard let event, event.type == .keyDown, let target = sender as? IMKTextInput else {
            return false
        }

        let modifiers = event.modifierFlags
        let key = Int(event.keyCode)
        if key == kVK_ANSI_Z,
           modifiers.intersection([.command, .control, .option, .shift]) == .command,
           restoreCorrection(in: target) {
            return true
        }
        correction = nil

        if !modifiers.intersection([.command, .control]).isEmpty {
            return apply(RASMKEY_FINISH, to: target)
        }

        if modifiers.contains(.option) {
            guard !modifiers.contains(.shift), let scalar = letterKeys[key] else {
                return apply(RASMKEY_FINISH, to: target)
            }
            return apply(RASMKEY_KEY, value: scalar.value, layer: RASMKEY_ALTERNATE, to: target)
        }

        switch key {
        case kVK_Space:
            return apply(RASMKEY_SPACE, to: target)
        case kVK_Delete:
            return apply(RASMKEY_BACKSPACE, to: target)
        case kVK_Escape:
            return apply(RASMKEY_CANCEL, to: target)
        default:
            guard let scalar = letterKeys[key] else {
                return apply(RASMKEY_FINISH, to: target)
            }
            let layer = modifiers.contains(.shift) ? RASMKEY_SHIFT : RASMKEY_BASE
            return apply(RASMKEY_KEY, value: scalar.value, layer: layer, to: target)
        }
    }

    override func commitComposition(_ sender: Any!) {
        correction = nil
        if let target = sender as? IMKTextInput {
            _ = apply(RASMKEY_FINISH, to: target)
        }
    }

    override func deactivateServer(_ sender: Any!) {
        commitComposition(sender)
        super.deactivateServer(sender)
    }

    override func candidates(_ sender: Any!) -> [Any]! {
        suggestions.map { NSAttributedString(string: $0) }
    }

    override func candidateSelected(_ candidateString: NSAttributedString!) {
        guard let candidateString,
              let index = suggestions.firstIndex(of: candidateString.string),
              let target = client() else {
            return
        }
        _ = apply(RASMKEY_SELECT_CANDIDATE, value: UInt32(index), to: target)
    }

    private func apply(
        _ kind: Int32, value: UInt32 = 0, layer: Int32 = RASMKEY_BASE, to target: IMKTextInput
    ) -> Bool {
        guard let reply = rasmkey_handle(session, UInt32(kind), value, UInt32(layer)) else {
            return false
        }
        defer { rasmkey_reply_free(reply) }
        let edit = rasmkey_reply_view(reply)

        if let commit = edit.commit {
            let text = String(cString: commit)
            target.insertText(text, replacementRange: currentInsertion)
            if let original = edit.original {
                correction = Correction(
                    original: String(cString: original), text: text, end: target.selectedRange()
                )
            }
        }
        if let preedit = edit.preedit {
            let text = String(cString: preedit)
            target.setMarkedText(
                text,
                selectionRange: NSRange(location: text.utf16.count, length: 0),
                replacementRange: currentInsertion
            )
        }

        let nextSuggestions = edit.candidates.map {
            String(cString: $0).split(separator: "\n").map(String.init)
        } ?? []
        if suggestions != nextSuggestions {
            suggestions = nextSuggestions
            if suggestions.isEmpty {
                panel?.hide()
            } else {
                panel?.update()
                panel?.show(kIMKLocateCandidatesBelowHint)
            }
        }
        return edit.handled
    }

    private func restoreCorrection(in target: IMKTextInput) -> Bool {
        guard let correction,
              correction.end.location != NSNotFound, correction.end.length == 0,
              target.selectedRange() == correction.end else {
            return false
        }
        let length = correction.text.utf16.count
        guard correction.end.location >= length else { return false }
        let range = NSRange(location: correction.end.location - length, length: length)
        guard target.attributedSubstring(from: range)?.string == correction.text else {
            return false
        }
        self.correction = nil
        target.insertText(correction.original, replacementRange: range)
        return true
    }

    private struct Correction {
        let original: String
        let text: String
        let end: NSRange
    }
}
