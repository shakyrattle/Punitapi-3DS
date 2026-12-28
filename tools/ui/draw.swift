// SPDX-License-Identifier: GPL-2.0-or-later
// Draws the bottom screen's pictures: swift tools/ui/draw.swift OUT_DIR. "make art" runs it; its PNGs are kept in data/ui.
import CoreGraphics
import Foundation
import ImageIO
typealias P = CGPoint
let out = CommandLine.arguments[1]
func rgb(_ h: Int, _ a: CGFloat = 1) -> CGColor { CGColor(srgbRed: CGFloat(h >> 16 & 255) / 255, green: CGFloat(h >> 8 & 255) / 255, blue: CGFloat(h & 255) / 255, alpha: a) }
func draw(_ name: String, _ w: Int, _ h: Int, _ body: (CGContext) -> Void) {
    let c = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    c.translateBy(x: 0, y: CGFloat(h)); c.scaleBy(x: 1, y: -1); body(c)
    let d = CGImageDestinationCreateWithURL(URL(fileURLWithPath: "\(out)/\(name).png") as CFURL, "public.png" as CFString, 1, nil)!
    CGImageDestinationAddImage(d, c.makeImage()!, nil); CGImageDestinationFinalize(d)
}
extension CGContext {
    func fill(_ p: CGPath, _ col: CGColor) { addPath(p); setFillColor(col); fillPath() }
    func line(_ p: CGPath, _ col: CGColor, _ w: CGFloat) { addPath(p); setStrokeColor(col); setLineWidth(w); setLineCap(.round); setLineJoin(.round); strokePath() }
    func grad(_ p: CGPath, _ a: CGColor, _ b: CGColor, _ y0: CGFloat, _ y1: CGFloat) {
        saveGState(); addPath(p); clip()
        drawLinearGradient(CGGradient(colorsSpace: nil, colors: [a, b] as CFArray, locations: [0, 1])!, start: P(x: 0, y: y0), end: P(x: 0, y: y1), options: [.drawsBeforeStartLocation, .drawsAfterEndLocation]); restoreGState()
    }
}
func rr(_ x: CGFloat, _ y: CGFloat, _ w: CGFloat, _ h: CGFloat, _ r: CGFloat) -> CGPath { CGPath(roundedRect: CGRect(x: x, y: y, width: w, height: h), cornerWidth: r, cornerHeight: r, transform: nil) }
func oval(_ x: CGFloat, _ y: CGFloat, _ rx: CGFloat, _ ry: CGFloat) -> CGPath { CGPath(ellipseIn: CGRect(x: x - rx, y: y - ry, width: 2 * rx, height: 2 * ry), transform: nil) }
func poly(_ v: [(CGFloat, CGFloat)], close: Bool = true) -> CGPath { let p = CGMutablePath(); p.move(to: P(x: v[0].0, y: v[0].1)); for q in v.dropFirst() { p.addLine(to: P(x: q.0, y: q.1)) }; if close { p.closeSubpath() }; return p }
func heart(_ x: CGFloat, _ y: CGFloat, _ s: CGFloat) -> CGPath { // s: half the width
    let p = CGMutablePath(); p.move(to: P(x: x, y: y + s * 0.92))
    p.addCurve(to: P(x: x - s, y: y - s * 0.25), control1: P(x: x - s * 0.35, y: y + s * 0.65), control2: P(x: x - s, y: y + s * 0.3))
    p.addCurve(to: P(x: x, y: y - s * 0.5), control1: P(x: x - s, y: y - s * 0.98), control2: P(x: x - s * 0.2, y: y - s * 1.0))
    p.addCurve(to: P(x: x + s, y: y - s * 0.25), control1: P(x: x + s * 0.2, y: y - s * 1.0), control2: P(x: x + s, y: y - s * 0.98))
    p.addCurve(to: P(x: x, y: y + s * 0.92), control1: P(x: x + s, y: y + s * 0.3), control2: P(x: x + s * 0.35, y: y + s * 0.65)); p.closeSubpath(); return p }
func wave(_ y: CGFloat, _ amp: CGFloat, _ len: CGFloat, _ phase: CGFloat, _ w: CGFloat, _ bottom: CGFloat) -> CGPath {
    let p = CGMutablePath(); p.move(to: P(x: 0, y: bottom)); var x: CGFloat = 0
    while x <= w { p.addLine(to: P(x: x, y: y + amp * cos((x + phase) / len * 2 * .pi))); x += 1 }; p.addLine(to: P(x: w, y: bottom)); p.closeSubpath(); return p }
let dark = rgb(0x6b4a35), plum = rgb(0x8d6bb0)
func dots(_ c: CGContext, _ col: CGColor, _ y0: CGFloat, _ y1: CGFloat) { var j = 0; var y = y0; while y < y1 { var x: CGFloat = j % 2 == 0 ? 10 : 26; while x < 330 { c.fill(oval(x, y, 4, 4), col); x += 32 }; y += 16; j += 1 } }

draw("back", 320, 240) { c in // behind the straw
    let all = rr(0, 0, 320, 240, 0); c.grad(all, rgb(0xfff3f7), rgb(0xffdfea), 0, 150); dots(c, rgb(0xffffff, 0.55), 10, 150)
    c.fill(rr(28, 126, 264, 30, 12), rgb(0xd9a3c0, 0.35))
}
draw("front", 320, 112) { c in // the cup: screen y 128 to 240
    let cup = poly([(34, 18), (286, 18), (276, 130), (44, 130)])
    c.grad(cup, rgb(0xffd3df), rgb(0xf5b0c6), 18, 112)
    c.saveGState(); c.addPath(cup); c.clip(); c.fill(wave(48, 4, 84, 20, 320, 130), rgb(0xffe6b0, 0.35)); c.fill(poly([(46, 18), (62, 18), (66, 130), (54, 130)]), rgb(0xffffff, 0.35)); c.restoreGState()
    c.line(cup, rgb(0xd98aa8), 2)
    let frill = CGMutablePath(); frill.move(to: P(x: 22, y: 14)); frill.addLine(to: P(x: 298, y: 14)); frill.addLine(to: P(x: 298, y: 31))
    for i in 0..<12 { let x = 298 - CGFloat(i) * 23; frill.addCurve(to: P(x: x - 23, y: 31), control1: P(x: x - 2, y: 44), control2: P(x: x - 21, y: 44)) }; frill.closeSubpath()
    c.saveGState(); c.setShadow(offset: CGSize(width: 0, height: -2), blur: 3, color: rgb(0x9a4a70, 0.4)); c.fill(frill, rgb(0xb596d8)); c.restoreGState()
    c.grad(frill, rgb(0xd0b7ee), rgb(0xbc9be0), 14, 41); c.line(frill, plum, 1.5)
    let rim = rr(14, 2, 292, 17, 8.5); c.grad(rim, rgb(0xd9c3f2), rgb(0xb392d8), 2, 19); c.line(rim, plum, 1.5); c.fill(rr(24, 5, 272, 3.5, 1.7), rgb(0xffffff, 0.55))
}
draw("straw", 32, 156) { c in // turned about its lower end
    let b = rr(5, 3, 22, 160, 4); c.fill(b, rgb(0xfdfaff)); c.saveGState(); c.addPath(b); c.clip()
    var y: CGFloat = -10; while y < 170 { c.fill(poly([(0, y + 16), (32, y), (32, y + 11), (0, y + 27)]), rgb(0xffa9c4)); y += 26 }
    c.fill(rr(8, 0, 4, 170, 2), rgb(0xffffff, 0.75)); c.fill(rr(21, 0, 6, 170, 0), rgb(0x8d6bb0, 0.18)); c.restoreGState(); c.line(b, plum, 2)
    c.fill(oval(16, 6, 8, 2.6), rgb(0xc79bb8)) }
func key(_ name: String, _ isHeart: Bool, _ down: Bool) { draw(name, 76, 72) { c in
    let y: CGFloat = (down ? 38 : 34) - (isHeart ? 2 : 0), foot: CGFloat = isHeart ? 38 : 41; let f: (CGFloat, CGFloat) -> CGPath = { yy, s in isHeart ? heart(38, yy + 1, s) : oval(38, yy, s * 0.92, s * 0.92) }
    c.fill(f(foot, 33), rgb(0xa5506f, 0.35)); c.fill(f(foot - 2, 33), plum); c.grad(f(y, 32), rgb(down ? 0xffd25e : 0xb18cd6), rgb(down ? 0xf5a93a : 0x9870c4), 6, 66)
    c.grad(f(y, 28.5), rgb(down ? 0xfff2b0 : 0xefe2fc), rgb(down ? 0xffd970 : 0xcfb4ec), 10, 62)
    c.saveGState(); c.addPath(f(y, 28.5)); c.clip(); c.fill(oval(isHeart ? 24 : 38, y - (isHeart ? 14 : 19), isHeart ? 8 : 15, isHeart ? 5 : 5), rgb(0xffffff, 0.75)); c.restoreGState() } }
key("heart", true, false); key("heart_on", true, true); key("round", false, false); key("round_on", false, true)
func arrow(_ name: String, _ col: Int, _ rim: Int) { draw(name, 32, 36) { c in let p = poly([(24, 6), (8, 18), (24, 30)]); c.line(p, rgb(rim), 9); c.line(p, rgb(col), 5); c.fill(p, rgb(col)) } }
arrow("side", 0xe3cdf6, 0x8d6bb0); arrow("side_on", 0xffd25e, 0xe8657f)

draw("menu", 320, 240) { c in // behind every menu page: the drink, with room for a title
    c.grad(rr(0, 0, 320, 240, 0), rgb(0xfffaf4), rgb(0xffeef4), 0, 240)
    dots(c, rgb(0xffd9e6, 0.55), 52, 240)
    c.saveGState(); c.translateBy(x: 0, y: 42); c.scaleBy(x: 1, y: -1)
    c.fill(wave(0, 3.5, 80, 0, 320, 60), rgb(0xffc2d6)); c.fill(wave(5, 3.5, 80, 32, 320, 60), rgb(0xff9dbd)); c.restoreGState() }
func pill(_ name: String, _ h: CGFloat, _ top: Int, _ bot: Int, _ rim: Int) { draw(name, 64, Int(h) + 6) { c in // stretched in the middle
    let r = h / 2; c.fill(rr(2, 5, 60, h - 2, r - 1), rgb(rim, 0.3)); let b = rr(2, 2, 60, h - 1, r - 0.5); c.grad(b, rgb(top), rgb(bot), 2, h); c.line(rr(3, 3, 58, h - 3, r - 1.5), rgb(rim), 2)
    c.fill(rr(r * 0.75, 6, 64 - r * 1.5, h * 0.16, h * 0.08), rgb(0xffffff, 0.6)) } }
for (n, h) in [("l", 38), ("s", 28)] as [(String, CGFloat)] {
    pill("pink_\(n)", h, 0xffc4d7, 0xff9dbd, 0xd14b7c); pill("blue_\(n)", h, 0xc6e9fd, 0x9ad3f7, 0x4a8fc2); pill("plum_\(n)", h, 0xe2cff7, 0xc6a9ea, 0x7d58a6); pill("cream_\(n)", h, 0xffffff, 0xfdf0f4, 0xc98aa3)
    draw("focus_\(n)", 72, Int(h) + 14) { c in c.line(rr(3.5, 3.5, 65, h + 6, h / 2 + 3), rgb(0xffb52e), 3) } }
draw("card", 64, 64) { c in c.fill(rr(1, 3, 62, 60, 14), rgb(0xd98aa8, 0.3)); c.fill(rr(1, 1, 62, 60, 14), rgb(0xffffff)); c.line(rr(2, 2, 60, 58, 13), rgb(0xf6bfd1), 2) }
draw("dot", 12, 12) { c in c.fill(oval(6, 6, 4, 4), rgb(0xf3c3d3)) }; draw("dot_on", 12, 12) { c in c.fill(oval(6, 6, 5, 5), rgb(0xff6f9c)) }

func icon(_ name: String, _ body: @escaping (CGContext) -> Void) { draw("i_" + name, 32, 32) { c in body(c) } }
let W = rgb(0xffffff)
icon("play") { c in let p = poly([(11, 8), (24, 16), (11, 24)]); c.fill(p, W); c.line(p, W, 4) }
icon("back") { c in c.line(poly([(19, 8), (11, 16), (19, 24)], close: false), W, 5) }
icon("next") { c in c.line(poly([(13, 8), (21, 16), (13, 24)], close: false), W, 5) }
icon("menu") { c in for y in [9, 16, 23] as [CGFloat] { c.line(poly([(8, y), (24, y)], close: false), W, 4) } }
icon("help") { c in let p = CGMutablePath(); p.move(to: P(x: 10.5, y: 11.5)); p.addCurve(to: P(x: 16, y: 18.5), control1: P(x: 10, y: 3), control2: P(x: 28, y: 6)); c.line(p, W, 4.2); c.fill(oval(16, 25, 2.6, 2.6), W) }
icon("again") { c in let p = CGMutablePath(); p.addArc(center: P(x: 16, y: 16), radius: 8, startAngle: -0.6, endAngle: 4.4, clockwise: false); c.line(p, W, 4); c.fill(poly([(12, 2), (12, 15), (21, 8.5)]), W) }
icon("door") { c in c.line(poly([(17, 7), (8, 7), (8, 25), (17, 25)], close: false), W, 4); c.line(poly([(14, 16), (25, 16)], close: false), W, 4); c.line(poly([(21, 11.5), (25.5, 16), (21, 20.5)], close: false), W, 4) }
icon("gear") { c in for i in 0..<8 { let a = CGFloat(i) * .pi / 4; c.line(poly([(16, 16), (16 + 10 * cos(a), 16 + 10 * sin(a))], close: false), W, 5) }; c.fill(oval(16, 16, 8.5, 8.5), W); c.setBlendMode(.clear); c.fill(oval(16, 16, 3.6, 3.6), W); c.setBlendMode(.normal) }
// the guide's subjects, in colour
func face(_ c: CGContext, _ x: CGFloat, _ y: CGFloat, _ r: CGFloat, _ col: Int) { c.fill(oval(x, y, r + 1.6, r + 1.6), dark); c.fill(oval(x, y, r, r), rgb(col)); c.fill(oval(x - r * 0.35, y - r * 0.45, r * 0.3, r * 0.2), rgb(0xffffff, 0.85))
    c.fill(oval(x - r * 0.4, y + r * 0.1, r * 0.12, r * 0.15), dark); c.fill(oval(x + r * 0.4, y + r * 0.1, r * 0.12, r * 0.15), dark)
    let m = CGMutablePath(); m.addArc(center: P(x: x, y: y + r * 0.2), radius: r * 0.24, startAngle: 0.2, endAngle: .pi - 0.2, clockwise: false); c.line(m, dark, max(1, r * 0.13)) }
func big(_ name: String, _ body: @escaping (CGContext) -> Void) { draw("g_" + name, 40, 40, body) }
big("star") { c in var v: [(CGFloat, CGFloat)] = []; for i in 0..<10 { let r: CGFloat = i % 2 == 0 ? 15 : 7.5, a = CGFloat(i) * .pi / 5 - .pi / 2; v.append((20 + r * cos(a), 21 + r * sin(a))) }; c.line(poly(v), dark, 5); c.fill(poly(v), rgb(0xffd23e)); c.line(poly(v), rgb(0xffd23e), 1.5) }
big("pad") { c in for (x, y, h) in [(9, 23, true), (20, 18, false), (31, 23, true)] as [(CGFloat, CGFloat, Bool)] { let p = h ? heart(x, y, 7.5) : oval(x, y, 7, 7); c.line(p, dark, 3); c.fill(p, rgb(h ? 0xffa9c4 : 0xffd970)) } }
big("house") { c in c.line(rr(8, 18, 24, 17, 2), dark, 3.5); c.fill(rr(8, 18, 24, 17, 2), rgb(0xffb765)); c.fill(rr(12, 20, 16, 7, 1), rgb(0xfff3d6)); let r = rr(4, 7, 32, 11, 4); c.line(r, dark, 3.5); c.fill(r, rgb(0xd3e46a)); for x in [12, 22] as [CGFloat] { c.fill(rr(x, 7, 5.5, 11, 0), rgb(0xffcf5c)) } }
big("find") { c in c.line(poly([(26, 26), (34, 34)], close: false), dark, 8); c.line(poly([(26, 26), (34, 34)], close: false), rgb(0xe8657f), 4); face(c, 17, 17, 11.5, 0xffb441); c.line(oval(17, 17, 13, 13), dark, 2.5) }
big("coin") { c in c.fill(oval(20, 20, 16, 16), dark); c.fill(oval(20, 20, 14.2, 14.2), rgb(0xffb52e)); face(c, 20, 20, 9.5, 0xffe066) }
big("cart") { c in c.line(poly([(4, 8), (9, 8), (14, 25), (31, 25)], close: false), dark, 4); let b = poly([(10, 12), (35, 12), (31, 22), (13, 22)]); c.line(b, dark, 4); c.fill(b, rgb(0xff85ab)); c.fill(oval(17, 32, 3.6, 3.6), dark); c.fill(oval(29, 32, 3.6, 3.6), dark) }
big("mix") { c in let g = poly([(9, 5), (31, 5), (27, 26), (13, 26)]); c.line(g, dark, 4); c.fill(g, rgb(0xe3f5ff)); c.saveGState(); c.addPath(g); c.clip(); c.fill(wave(12, 1.5, 14, 0, 40, 30), rgb(0x8bd5f6)); c.restoreGState(); face(c, 20, 18, 5, 0xffb441); let b = rr(11, 28, 18, 8, 2); c.line(b, dark, 3); c.fill(b, rgb(0xe8455a)) }
big("clock") { c in c.fill(oval(20, 20, 16.5, 16.5), dark); c.fill(oval(20, 20, 14, 14), rgb(0xfffaf0)); c.line(poly([(20, 20), (20, 10)], close: false), rgb(0xe8455a), 3.4); c.line(poly([(20, 20), (27, 22)], close: false), dark, 3); c.fill(oval(20, 20, 2.4, 2.4), dark) }
