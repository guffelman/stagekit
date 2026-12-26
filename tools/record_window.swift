import CoreGraphics
import Foundation
import ScreenCaptureKit

final class Watcher: NSObject, SCStreamDelegate, SCRecordingOutputDelegate {
    func stream(_ stream: SCStream, didStopWithError error: Error) { print("stopped: \(error)") }
    func recordingOutput(_ output: SCRecordingOutput, didFailWithError error: Error) { print("failed: \(error)") }
    func recordingOutputDidStartRecording(_ output: SCRecordingOutput) {
        print("recording \(Date().timeIntervalSince1970)")
        fflush(stdout)
    }
}

let owner = Int32(CommandLine.arguments[1])!
let file = URL(fileURLWithPath: CommandLine.arguments[2])
let seconds = Double(CommandLine.arguments[3])!
_ = CGMainDisplayID()
let watcher = Watcher()

Task {
    do {
        let content = try await SCShareableContent.excludingDesktopWindows(false, onScreenWindowsOnly: false)
        guard let window = content.windows.first(where: {
            $0.owningApplication?.processID == owner && $0.frame.height > 200
        }) else {
            print("no window")
            exit(1)
        }
        let setup = SCStreamConfiguration()
        setup.width = 1280
        setup.height = Int(1280 * window.frame.height / window.frame.width) / 2 * 2
        setup.minimumFrameInterval = CMTime(value: 1, timescale: 60)
        setup.showsCursor = false
        let stream = SCStream(filter: SCContentFilter(desktopIndependentWindow: window), configuration: setup, delegate: watcher)
        let output = SCRecordingOutputConfiguration()
        output.outputURL = file
        output.outputFileType = .mp4
        let recording = SCRecordingOutput(configuration: output, delegate: watcher)
        try stream.addRecordingOutput(recording)
        try await stream.startCapture()
        try await Task.sleep(for: .seconds(seconds))
        try await stream.stopCapture()
        try await Task.sleep(for: .seconds(1))
        exit(0)
    } catch {
        print("error: \(error)")
        exit(1)
    }
}
RunLoop.main.run()
