// SPDX-License-Identifier: GPL-2.0-or-later
// Draws the QR code that installs the newest release from the 3DS itself (3dsDL > Scan QR Code, or FBI > Remote
// Install > Scan QR Code):
//
//   swift tools/make_qr.swift docs/install-qr.png
//
// It holds the address of the latest release's punitapi.cia, so it stays the same for every release. The picture is
// read back before it is saved. Big, plain squares with a wide white border: the 3DS's cameras see little detail.
import AppKit
import CoreImage

let address = "https://github.com/shakyrattle/Punitapi-3DS/releases/latest/download/punitapi.cia"
let square = 10, border = 4

let filter = CIFilter(name: "CIQRCodeGenerator")!
filter.setValue(address.data(using: .isoLatin1)!, forKey: "inputMessage")
filter.setValue("L", forKey: "inputCorrectionLevel") // the fewest, so the biggest, squares
let code = filter.outputImage!
let modules = Int(code.extent.width)
let small = CIContext().createCGImage(code, from: code.extent)!
let side = (modules + 2 * border) * square

let picture = CGContext(data: nil, width: side, height: side, bitsPerComponent: 8, bytesPerRow: 0,
                        space: CGColorSpaceCreateDeviceGray(), bitmapInfo: CGImageAlphaInfo.none.rawValue)!
picture.setFillColor(gray: 1, alpha: 1)
picture.fill(CGRect(x: 0, y: 0, width: side, height: side))
picture.interpolationQuality = .none
picture.draw(small, in: CGRect(x: border * square, y: border * square, width: modules * square, height: modules * square))
let image = picture.makeImage()!

let detector = CIDetector(ofType: CIDetectorTypeQRCode, context: nil, options: nil)!
let found = detector.features(in: CIImage(cgImage: image)).compactMap { ($0 as? CIQRCodeFeature)?.messageString }
guard found == [address] else { fatalError("The code doesn't read back: \(found)") }
let png = NSBitmapImageRep(cgImage: image).representation(using: .png, properties: [:])!
try! png.write(to: URL(fileURLWithPath: CommandLine.arguments[1]))
print("\(side) x \(side), \(modules) squares a side: \(found[0])")
