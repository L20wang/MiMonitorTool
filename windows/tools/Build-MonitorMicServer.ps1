# JDK 21 and Android SDK Platform 35 / Build Tools 36.0.0
$ErrorActionPreference = 'Stop'
$android = Join-Path $env:ANDROID_HOME 'platforms\android-35\android.jar'
$d8 = Join-Path $env:ANDROID_HOME 'build-tools\36.0.0\lib\d8.jar'
$source = Join-Path $PSScriptRoot 'MonitorMicServer.java'
$target = Join-Path $PSScriptRoot '..\Assets\MonitorMicServer.jar'
$temp = New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) ([IO.Path]::GetRandomFileName()))
try {
    & "$env:JAVA_HOME\bin\javac.exe" --release 11 -classpath $android -d $temp.FullName $source
    if ($LASTEXITCODE) { throw 'javac failed' }
    $classes = Get-ChildItem -LiteralPath $temp.FullName -Filter '*.class' | ForEach-Object FullName
    $jar = Join-Path $temp.FullName 'MonitorMicServer.jar'
    & "$env:JAVA_HOME\bin\java.exe" -cp $d8 com.android.tools.r8.D8 --min-api 29 --lib $android --output $jar $classes
    if ($LASTEXITCODE) { throw 'D8 failed' }
    Copy-Item -LiteralPath $jar -Destination $target -Force
    Get-FileHash -LiteralPath $target
} finally {
    Get-ChildItem -LiteralPath $temp.FullName -File | Remove-Item
    Remove-Item -LiteralPath $temp.FullName
}
