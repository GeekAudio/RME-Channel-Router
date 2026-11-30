import AppKit
import CoreGraphics
// Reuse the official TotalMix base and wordmark pixel-for-pixel; replace only its function area.
let source = URL(fileURLWithPath: CommandLine.arguments[1])
let output = URL(fileURLWithPath: CommandLine.arguments[2])
let original = NSBitmapImageRep(data: try Data(contentsOf: source))!
let rep = NSBitmapImageRep(data: try Data(contentsOf: source))!
precondition(rep.pixelsWide == 1024 && rep.pixelsHigh == 1024 && rep.samplesPerPixel == 4 && rep.bitsPerSample == 8)
// The official face uses an identical color along each unobstructed scanline.
// Restore those scanlines where the old dial used to be. The RME lettering starts below this area.
for y in 150..<710 {
    var pixel = [UInt](repeating: 0, count: 4)
    original.getPixel(&pixel, atX: 180, y: y)
    for x in 210..<815 { rep.setPixel(&pixel, atX: x, y: y) }
}
let context = CGContext(data: nil, width: 1024, height: 1024, bitsPerComponent: 8, bytesPerRow: 4096,
                        space: CGColorSpace(name: CGColorSpace.sRGB)!,
                        bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
context.translateBy(x: 0, y: 1024)
context.scaleBy(x: 1, y: -1)
let center = CGPoint(x: 512, y: 428)
context.setFillColor(CGColor(gray: 0.275, alpha: 1))
context.fillEllipse(in: CGRect(x: center.x-249, y: center.y-249, width: 498, height: 498))
let orange = CGColor(srgbRed: 0.957, green: 0.357, blue: 0.118, alpha: 1)
let white = CGColor(gray: 1, alpha: 1)
func point(_ degrees: CGFloat, _ radius: CGFloat) -> CGPoint {
    let angle = degrees * .pi / 180
    return CGPoint(x: center.x + cos(angle)*radius, y: center.y + sin(angle)*radius)
}
func returnPath(start: CGFloat, end: CGFloat, color: CGColor) {
    let radius: CGFloat = 218
    context.setStrokeColor(color); context.setLineWidth(24); context.setLineCap(.round)
    context.beginPath(); context.move(to: point(start, radius))
    for a in stride(from: start+1, through: end-10, by: 1) { context.addLine(to: point(a, radius)) }
    context.strokePath()
    let angle = end * .pi / 180, tip = point(end, radius)
    let tangent = CGVector(dx: -sin(angle), dy: cos(angle)), normal = CGVector(dx: cos(angle), dy: sin(angle))
    let base = CGPoint(x: tip.x-tangent.dx*42, y: tip.y-tangent.dy*42)
    context.setFillColor(color); context.beginPath(); context.move(to: tip)
    context.addLine(to: CGPoint(x: base.x+normal.dx*22, y: base.y+normal.dy*22))
    context.addLine(to: CGPoint(x: base.x-normal.dx*22, y: base.y-normal.dy*22));context.closePath();context.fillPath()
}
// Upper white arc: playback / send. Lower orange arc: capture / return.
returnPath(start: 210, end: 390, color: white)
returnPath(start: 45, end: 195, color: orange)
// Audio motif shares the exact center of the functional ring.
for (x,height,color) in [(470.0,66.0,white),(512.0,118.0,orange),(554.0,90.0,white)] {
    context.setStrokeColor(color);context.setLineWidth(22);context.setLineCap(.round)
    context.move(to: CGPoint(x:x,y:center.y-height/2));context.addLine(to: CGPoint(x:x,y:center.y+height/2));context.strokePath()
}
let overlay = context.data!.assumingMemoryBound(to: UInt8.self)
for y in 0..<1024 { for x in 0..<1024 {
    let i = y*4096+x*4, alpha = UInt(overlay[i+3])
    if alpha == 0 { continue }
    var base = [UInt](repeating:0,count:4);rep.getPixel(&base,atX:x,y:y)
    for ch in 0..<3 { base[ch] = min(255, UInt(overlay[i+ch]) + (base[ch]*(255-alpha)+127)/255) }
    base[3] = alpha+(base[3]*(255-alpha)+127)/255;rep.setPixel(&base,atX:x,y:y)
} }
let data = rep.representation(using:.png,properties:[:])!
try data.write(to:output)
let saved = NSBitmapImageRep(data:data)!
var preserved = true
for y in 710..<880 { for x in 0..<1024 {
    var first=[UInt](repeating:0,count:4),second=first
    original.getPixel(&first,atX:x,y:y);saved.getPixel(&second,atX:x,y:y)
    if first != second { preserved=false }
} }
precondition(preserved,"Official wordmark pixels changed")
print("Official base retained; RME wordmark pixels identical; function center (512, 428), original 498px diameter.")
