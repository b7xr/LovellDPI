$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
Set-Location -LiteralPath $PSScriptRoot
function New-InstallerImage([string]$Name,[int]$Height){
 $large=$Height -gt 100
 $bitmap=[Drawing.Bitmap]::new(493,$Height,[Drawing.Imaging.PixelFormat]::Format24bppRgb)
 $graphics=[Drawing.Graphics]::FromImage($bitmap)
 $graphics.Clear([Drawing.Color]::White)
 $graphics.SmoothingMode=[Drawing.Drawing2D.SmoothingMode]::AntiAlias
 $graphics.InterpolationMode=[Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
 $logo=[Drawing.Image]::FromFile((Join-Path $PSScriptRoot 'assets\Lovell.png'))
 $graphics.PixelOffsetMode=[Drawing.Drawing2D.PixelOffsetMode]::HighQuality
 if($large){
    $clip=[Drawing.Rectangle]::new(0,0,156,$Height)
    $gradient=[Drawing.Drawing2D.LinearGradientBrush]::new($clip,[Drawing.Color]::FromArgb(9,11,12),[Drawing.Color]::FromArgb(13,36,29),[single]72)
    $graphics.SetClip($clip)
    $graphics.FillRectangle($gradient,$clip)
    $p=[Drawing.Pen]::new([Drawing.Color]::FromArgb(70,114,237,185),[single]1)
    for($i=0;$i -lt 23;$i++){
       $graphics.DrawBezier($p,-5,(223+$i*3),68,(150+$i*5),110,(320-$i*6),166,(199+$i*4))
    }
    $graphics.DrawImage($logo,[Drawing.Rectangle]::new(39,58,78,78))
    $font=[Drawing.Font]::new('Segoe UI',18,[Drawing.FontStyle]::Bold,[Drawing.GraphicsUnit]::Pixel)
    $fmt=[Drawing.StringFormat]::new()
    $fmt.Alignment=[Drawing.StringAlignment]::Center
    $graphics.DrawString('LovellDPI',$font,[Drawing.Brushes]::White,[Drawing.PointF]::new(78,144),$fmt)
    $fmt.Dispose();$font.Dispose();$gradient.Dispose();$p.Dispose()
 }else{
    $graphics.DrawImage($logo,[Drawing.Rectangle]::new(437,8,42,42))
 }
 $bitmap.Save((Join-Path $PSScriptRoot ('assets\'+$Name)),[Drawing.Imaging.ImageFormat]::Bmp)
 $logo.Dispose();$graphics.Dispose();$bitmap.Dispose()
}
New-InstallerImage 'Dialog.bmp' 312
New-InstallerImage 'Banner.bmp' 58
function ConvertTo-RtfText([string]$s) {
 $b=[Text.StringBuilder]::new()
 foreach($c in $s.ToCharArray()){
  if([int]$c -gt 127){[void]$b.Append('\u'+[int]$c+'?')}
  elseif($c -in @('\','{','}')){[void]$b.Append('\'+$c)}
  else{[void]$b.Append($c)}
 }
 return $b.ToString()
}
$lines=@(
  'LovellDPI  2.7.0',
  'Windows 10 ve 11  •  x64',
  'Kurulum paneli, bağlantı hizmetini ve WinDivert sürücü dosyalarını ekler. İlk açılışta hizmet kapalıdır. Masaüstünden LovellDPI uygulamasını başlat ve güç düğmesine bas.',
  'Discord, PTB ve Roblox için ilgili alan adları seçilidir. Sekiz bağlantı profili ve otomatik profil bulma içerir. Oyun ve ses trafiği için VPN kurulmaz. Uygulamaların kendileri ve isteğe bağlı SplitWire araçları ayrıca kurulur.',
  'Ağ kartının DNS ve MTU ayarları korunur. Hizmet açıkken seçilen adreslerin standart UDP sorguları varsayılan olarak Yandex DNS üzerinden çözülebilir. Profiller ekranından Windows veya Quad9 seçilebilir.',
  'Açık kaynak bileşenleri',
  'GoodbyeDPI (Apache 2.0), WinDivert (LGPLv3), SplitWire-Turkey profil verileri (MIT). Lisans metinleri uygulamanın Lisanslar klasöründedir. Bu bağımsız araç Discord veya Roblox tarafından yayımlanmamıştır.'
)
$rtf='{\rtf1\ansi\ansicpg1254\uc1\deff0{\fonttbl{\f0\fswiss Segoe UI;}}{\colortbl;\red15\green75\blue59;\red31\green36\blue58;}'
for($i=0;$i -lt $lines.Count;$i++){
 $style=if($i -eq 0){'\b\fs24\cf1 '}elseif($i -eq 5){'\b\fs20\cf1 '}else{'\b0\fs18\cf2 '}
 $rtf+='\pard\sa112\f0'+$style+(ConvertTo-RtfText $lines[$i])+'\par '
}
[IO.File]::WriteAllText((Join-Path $PSScriptRoot 'assets\Bilgi.rtf'),$rtf+'}',[Text.Encoding]::ASCII)




