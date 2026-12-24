import Foundation
import Vision

let request = VNRecognizeTextRequest()
// The default level fails on GitHub's virtual Macs, and reads "0.1.0" as "O.1.0".
request.recognitionLevel = .fast
request.usesLanguageCorrection = false
try VNImageRequestHandler(url: URL(fileURLWithPath: CommandLine.arguments[1])).perform([request])
for observation in request.results ?? [] {
  print(observation.topCandidates(1).first?.string ?? "")
}
