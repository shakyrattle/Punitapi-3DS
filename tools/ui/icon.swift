// SPDX-License-Identifier: GPL-2.0-or-later
// Puts a sprite on the icon's background, 48x48: swift tools/ui/icon.swift SPRITE.png icon.png. The sprite keeps its size and is centred.
import AppKit
let N = 48, big = 8 // the background is drawn 8 times larger and scaled down, the sprite is copied pixel by pixel
func rgb(_ h: Int, _ a: CGFloat = 1) -> CGColor { CGColor(srgbRed: CGFloat(h >> 16 & 255) / 255, green: CGFloat(h >> 8 & 255) / 255, blue: CGFloat(h & 255) / 255, alpha: a) }
func context(_ n: Int) -> CGContext { CGContext(data: nil, width: n, height: n, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)! }
let b = context(N * big); b.scaleBy(x: CGFloat(big), y: CGFloat(big)) // y goes up
b.drawLinearGradient(CGGradient(colorsSpace: nil, colors: [rgb(0xff9cc4), rgb(0xffd3e4)] as CFArray, locations: [0, 1])!, start: CGPoint(x: 0, y: 14), end: CGPoint(x: 0, y: 48), options: [.drawsBeforeStartLocation, .drawsAfterEndLocation])
func dot(_ x: CGFloat, _ y: CGFloat, _ r: CGFloat, _ c: CGColor) { b.setFillColor(c); b.fillEllipse(in: CGRect(x: x - r, y: y - r, width: 2 * r, height: 2 * r)) }
for (x, y) in [(4, 44), (14, 46), (24, 43), (34, 46), (44, 44), (2, 33), (46, 33)] as [(CGFloat, CGFloat)] { dot(x, y, 1.8, rgb(0xffffff, 0.65)) }
func wave(_ y: CGFloat, _ phase: CGFloat, _ c: CGColor) { // the drink
    b.move(to: CGPoint(x: 0, y: 0)); var x: CGFloat = 0; while x <= 48 { b.addLine(to: CGPoint(x: x, y: y + 1.8 * cos((x + phase) / 24 * 2 * .pi))); x += 0.5 }; b.addLine(to: CGPoint(x: 48, y: 0)); b.closePath(); b.setFillColor(c); b.fillPath() }
wave(17, 0, rgb(0xfff3f7)); wave(12, 9, rgb(0xb9a2ea))
for (x, y) in [(4, 4), (44, 4)] as [(CGFloat, CGFloat)] { dot(x, y, 2.6, rgb(0x7d5cc0)); dot(x - 0.8, y + 0.9, 0.8, rgb(0xffffff, 0.8)) } // pearls
let r = NSBitmapImageRep(data: try! Data(contentsOf: URL(fileURLWithPath: CommandLine.arguments[1])))!, s = r.cgImage!
var x0 = r.pixelsWide, y0 = r.pixelsHigh, x1 = 0, y1 = 0
for y in 0..<r.pixelsHigh { for x in 0..<r.pixelsWide where r.colorAt(x: x, y: y)!.alphaComponent > 0.1 { x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y) } }
let w = x1 - x0 + 1, h = y1 - y0 + 1; precondition(w <= N && h <= N, "the sprite is larger than the icon")
let c = context(N); c.interpolationQuality = .high; c.draw(b.makeImage()!, in: CGRect(x: 0, y: 0, width: N, height: N)); c.interpolationQuality = .none
c.draw(s.cropping(to: CGRect(x: x0, y: y0, width: w, height: h))!, in: CGRect(x: (N - w) / 2, y: (N - h) / 2, width: w, height: h))
let d = CGImageDestinationCreateWithURL(URL(fileURLWithPath: CommandLine.arguments[2]) as CFURL, "public.png" as CFString, 1, nil)!
CGImageDestinationAddImage(d, c.makeImage()!, nil); CGImageDestinationFinalize(d)
