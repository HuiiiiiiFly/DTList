using namespace System.Drawing
using namespace System.Drawing.Drawing2D
using namespace System.IO
$ErrorActionPreference="Stop"
Add-Type -AssemblyName System.Drawing
$sizes=@(16,20,24,32,40,48,64,96,128,256)
$images=@()
foreach ($size in $sizes) {
    $bitmap=[Bitmap]::new($size,$size)
    $g=[Graphics]::FromImage($bitmap)
    $g.SmoothingMode=[SmoothingMode]::AntiAlias
    $g.PixelOffsetMode=[PixelOffsetMode]::HighQuality
    $g.ScaleTransform($size/128.0,$size/128.0)
    $path=[GraphicsPath]::new()
    $path.AddArc(4,4,54,54,180,90)
    $path.AddArc(70,4,54,54,270,90)
    $path.AddArc(70,70,54,54,0,90)
    $path.AddArc(4,70,54,54,90,90)
    $path.CloseFigure()
    $grad=[LinearGradientBrush]::new([Point]::new(28,6),[Point]::new(88,123),[Color]::FromArgb(60,181,158),[Color]::FromArgb(14,102,91))
    $g.FillPath($grad,$path)
    $g.SetClip($path)
    $sun=[SolidBrush]::new([Color]::FromArgb(255,219,141))
    $g.FillEllipse($sun,28,25,24,24)
    $hills=[SolidBrush]::new([Color]::FromArgb(52,180,246,219))
    $g.FillEllipse($hills,38,86,151,99)
    $g.FillEllipse($hills,-61,99,159,94)
    $pen=[Pen]::new([Color]::White,14)
    $pen.LineJoin=[LineJoin]::Round
    $pen.StartCap=$pen.EndCap=[LineCap]::Round
    $g.DrawLines($pen,[Point[]]@([Point]::new(31,69),[Point]::new(54,90),[Point]::new(99,39)))
    $out=[MemoryStream]::new()
    $bitmap.Save($out,[Imaging.ImageFormat]::Png)
    $images+=,($out.ToArray())
    foreach($obj in @($out,$pen,$hills,$sun,$path,$grad,$g,$bitmap)){ $obj.Dispose() }
}
$stream=[BinaryWriter]::new([File]::Create("$PSScriptRoot\dt.ico"))
$stream.Write([uint16]0)
$stream.Write([uint16]1)
$stream.Write([uint16]$sizes.Count)
$offset=6+16*$sizes.Count
for ($i=0;$i -lt $sizes.Count;$i++){
    $stream.Write([byte]($sizes[$i]%256))
    $stream.Write([byte]($sizes[$i]%256))
    $stream.Write([uint16]0)
    $stream.Write([uint16]1)
    $stream.Write([uint16]32)
    $stream.Write([int]$images[$i].Length)
    $stream.Write([int]$offset)
    $offset+=$images[$i].Length
}
foreach ($png in $images) { $stream.Write([byte[]]$png) }
$stream.Dispose()
