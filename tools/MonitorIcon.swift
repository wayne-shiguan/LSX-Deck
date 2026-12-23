import AppKit
import Foundation
let root=URL(fileURLWithPath:CommandLine.arguments[1])
let scale:CGFloat=1
func color(_ r:CGFloat,_ g:CGFloat,_ b:CGFloat)->NSColor {NSColor(srgbRed:r/255,green:g/255,blue:b/255,alpha:1)}
for n in [16,32,128,256,512] {
    for s in [1,2] {
        let px=n*s
        let rep=NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:px,pixelsHigh:px,bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:0,bitsPerPixel:0)!
        let ctx=NSGraphicsContext(bitmapImageRep:rep)!
        NSGraphicsContext.saveGraphicsState();NSGraphicsContext.current=ctx
        ctx.cgContext.scaleBy(x:CGFloat(px)/1024,y:CGFloat(px)/1024)
        let bg=NSBezierPath(roundedRect:NSRect(x:74,y:74,width:876,height:876),xRadius:201,yRadius:201)
        NSGradient(colors:[color(6,37,44),color(8,85,86),color(25,122,113)])!.draw(in:bg,angle:55)
        let white=color(225,255,242),mint=color(115,250,202)
        let display=NSBezierPath(roundedRect:NSRect(x:190,y:315,width:644,height:438),xRadius:57,yRadius:57)
        display.lineWidth=38;white.setStroke();display.stroke()
        let foot=NSBezierPath(roundedRect:NSRect(x:346,y:216,width:332,height:38),xRadius:19,yRadius:19)
        white.setFill();foot.fill()
        let arrow=NSBezierPath()
        arrow.move(to:NSPoint(x:447,y:427));arrow.line(to:NSPoint(x:619,y:534))
        arrow.line(to:NSPoint(x:447,y:641));arrow.close()
        mint.setFill();arrow.fill()
        ctx.flushGraphics();NSGraphicsContext.restoreGraphicsState()
        let suffix=s==1 ? "" : "@2x"
        try rep.representation(using:.png,properties:[:])!.write(to:root.appendingPathComponent("icon_\(n)x\(n)\(suffix).png"))
    }
}
