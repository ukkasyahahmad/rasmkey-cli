import Carbon
import Foundation

enum InputSourceRegistration {
    static func enable(bundle: Bundle) -> Int32 {
        guard let identifier = bundle.bundleIdentifier else { return 1 }
        let status = TISRegisterInputSource(bundle.bundleURL as CFURL)
        guard status == noErr else {
            NSLog("RasmKey input source registration failed (%d)", status)
            return 1
        }

        let filter = [kTISPropertyBundleID as String: identifier] as CFDictionary
        guard let list = TISCreateInputSourceList(filter, true)?.takeRetainedValue() else {
            return 1
        }
        for index in 0..<CFArrayGetCount(list) {
            guard let pointer = CFArrayGetValueAtIndex(list, index) else { continue }
            let source = Unmanaged<TISInputSource>.fromOpaque(pointer).takeUnretainedValue()
            if TISEnableInputSource(source) == noErr {
                return 0
            }
        }
        NSLog("RasmKey input source may appear after signing out and back in")
        return 1
    }
}
