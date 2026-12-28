import AppKit
let out=URL(fileURLWithPath:CommandLine.arguments[1])
for size in [16,32,128,256,512] {
 for scale in [1,2] {
 let n=size*scale
 let bitmap=NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:n,pixelsHigh:n,bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:0,bitsPerPixel:0)!
 NSGraphicsContext.saveGraphicsState()
 NSGraphicsContext.current=NSGraphicsContext(bitmapImageRep:bitmap)
 let f=CGFloat(n)/1024
 NSGraphicsContext.current!.cgContext.scaleBy(x:f,y:f)
 let base=NSBezierPath(roundedRect:NSRect(x:90,y:90,width:844,height:844),xRadius:192,yRadius:192)
 NSGradient(starting:NSColor(srgbRed:0.11,green:0.07,blue:0.34,alpha:1),ending:NSColor(srgbRed:0.13,green:0.22,blue:0.49,alpha:1))!.draw(in:base,angle:60)
 for (i,height) in [144,310,504,340,182].enumerated(){
 let h=CGFloat(height)
 let p=NSBezierPath(roundedRect:NSRect(x:221+CGFloat(i)*126,y:512-h/2,width:78,height:h),xRadius:39,yRadius:39)
 NSColor(srgbRed:0.19+0.19*CGFloat(i),green:0.92-0.12*CGFloat(i),blue:1,alpha:1).setFill();p.fill()
 }
 NSGraphicsContext.restoreGraphicsState()
 let file="icon_\(size)x\(size)"+(scale==2 ? "@2x":"")+".png"
 try bitmap.representation(using:.png,properties:[:])!.write(to:out.appendingPathComponent(file))
 }
}
