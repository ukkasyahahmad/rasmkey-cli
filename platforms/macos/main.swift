import AppKit
import InputMethodKit

let plist = Bundle.main
if CommandLine.arguments.dropFirst().elementsEqual(["--register-input-source"]) {
    exit(InputSourceRegistration.enable(bundle: plist))
}
guard let name = plist.object(forInfoDictionaryKey: "InputMethodConnectionName") as? String,
      let identifier = plist.bundleIdentifier,
      let server = IMKServer(name: name, bundleIdentifier: identifier) else {
    fatalError("Could not start the RasmKey input method")
}

let application = NSApplication.shared
application.setActivationPolicy(.prohibited)
withExtendedLifetime(server) {
    application.run()
}
