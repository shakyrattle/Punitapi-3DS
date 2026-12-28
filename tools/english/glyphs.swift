import CoreText
import CoreGraphics
import Foundation
// SPDX-License-Identifier: GPL-2.0-or-later
// swift glyphs.swift FONT.ttf OUT: every ASCII glyph at 256 px per em, 1 byte per pixel. Record: code u16, advance i16, x i16, y i16 (top, from baseline up), w u16, h u16, data
let a=CommandLine.arguments
let d=CTFontManagerCreateFontDescriptorsFromURL(URL(fileURLWithPath:a[1]) as CFURL) as! [CTFontDescriptor]
let f=CTFontCreateWithFontDescriptor(d[0],256,nil); var out=Data()
print(CTFontCopyFullName(f),"asc",CTFontGetAscent(f),"desc",CTFontGetDescent(f),"cap",CTFontGetCapHeight(f),"x",CTFontGetXHeight(f), CTFontCopyName(f,kCTFontLicenseNameKey) ?? "" as CFString, CTFontCopyName(f,kCTFontCopyrightNameKey) ?? "" as CFString)
func p(_ v:Int){ var x=UInt16(truncatingIfNeeded:v).littleEndian; withUnsafeBytes(of:&x){out.append(contentsOf:$0)} }
for c in 33...126 { var u=UniChar(c),g=CGGlyph(0); CTFontGetGlyphsForCharacters(f,&u,&g,1); var ad=CGSize.zero; CTFontGetAdvancesForGlyphs(f,.horizontal,&g,&ad,1); var r=CGRect.zero; CTFontGetBoundingRectsForGlyphs(f,.horizontal,&g,&r,1)
 let x=Int(floor(r.minX)),y=Int(floor(r.minY)),w=Int(ceil(r.maxX))-x,h=Int(ceil(r.maxY))-y; var b=[UInt8](repeating:0,count:w*h)
 b.withUnsafeMutableBytes{ q in let cx=CGContext(data:q.baseAddress,width:w,height:h,bitsPerComponent:8,bytesPerRow:w,space:CGColorSpaceCreateDeviceGray(),bitmapInfo:0)!; cx.setFillColor(gray:1,alpha:1); var pt=CGPoint(x:-x,y:-y); CTFontDrawGlyphs(f,&g,&pt,1,cx) }
 p(c);p(Int(ad.width.rounded()));p(x);p(y+h);p(w);p(h);out.append(contentsOf:b) }
try! out.write(to:URL(fileURLWithPath:a[2]))
