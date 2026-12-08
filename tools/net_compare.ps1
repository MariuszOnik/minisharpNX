# Porównanie z prawdziwym C#: ten sam program w .NET i w MiniSharpie, wyniki obok siebie.
#   powershell -ExecutionPolicy Bypass -File tools\net_compare.ps1 tests\csharp_compat.cs
#   powershell -ExecutionPolicy Bypass -File tools\net_compare.ps1 tests\projects\astar
# Potrzebny .NET SDK (dotnet). Program w .NET: bez ImplicitUsings i Nullable (jak w MiniSharpie: using piszesz sam),
# kultura niezmienna (liczby z kropką) i UTF-8 na wyjściu. Wyniki: build\net\<nazwa>\net.txt i ms.txt; kod 0 = te same.
param([Parameter(Mandatory = $true)][string]$Target)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dotnet = if (Test-Path 'C:\Program Files\dotnet\dotnet.exe') { 'C:\Program Files\dotnet\dotnet.exe' } else { 'dotnet' }
$full = (Resolve-Path $Target).Path
$name = [IO.Path]::GetFileNameWithoutExtension($full.TrimEnd('\'))
$dir = Join-Path $root "build\net\$name"
if (Test-Path $dir) { Remove-Item -Recurse -Force $dir }
New-Item -ItemType Directory -Force $dir | Out-Null

if (Test-Path $full -PathType Container) { Copy-Item (Join-Path $full '*.cs') $dir }
else { Copy-Item $full $dir }
$csproj = @'
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>Exe</OutputType>
    <TargetFramework>net10.0</TargetFramework>
    <ImplicitUsings>disable</ImplicitUsings>
    <Nullable>disable</Nullable>
    <NoWarn>CS0618;CS0168;CS0219;CS0414;CS0649;CS0169</NoWarn>
  </PropertyGroup>
</Project>
'@
[IO.File]::WriteAllText((Join-Path $dir "$name.csproj"), $csproj)
# MiniSharp zna System, kolekcje i LINQ bez using (łagodność, którą testy wykorzystują); .NET dostaje to samo
# Kultura niezmienna od startu (liczby z kropką), ale z normalnym porównywaniem napisów (tryb InvariantGlobalization
# porównywałby je po kodach znaków, czego zwykły .NET nie robi)
[IO.File]::WriteAllText((Join-Path $dir "__MiniSharpUsings.cs"),
    "global using System;`nglobal using System.Collections.Generic;`nglobal using System.Linq;`n" +
    "static class __MiniSharpCulture {`n    [System.Runtime.CompilerServices.ModuleInitializer]`n" +
    "    internal static void Init() { System.Globalization.CultureInfo.DefaultThreadCurrentCulture = System.Globalization.CultureInfo.InvariantCulture;`n" +
    "        System.Globalization.CultureInfo.CurrentCulture = System.Globalization.CultureInfo.InvariantCulture; }`n}`n")

$env:DOTNET_CLI_TELEMETRY_OPTOUT = '1'; $env:DOTNET_NOLOGO = '1'
$env:MS_CULTURE = 'invariant'   # MiniSharp startuje z tą samą kulturą co .NET wyżej (bez tego wziąłby język Windows)
& cmd.exe /c "`"$dotnet`" build `"$dir`" -c Release -v q -o `"$dir\bin`" > `"$dir\build.txt`" 2>&1"
if ($LASTEXITCODE -ne 0) { Get-Content $dir\build.txt | Select-String 'error' | Select-Object -First 10; Write-Host ".NET: kompilacja nie przeszla (build\net\$name\build.txt)"; exit 2 }

# wyjście w UTF-8; program uruchamiany z folderu kopii (pliki zapisuje obok siebie, jak w MiniSharpie)
Push-Location $dir
& cmd.exe /c "chcp 65001 >nul & `"$dotnet`" bin\$name.dll > net.txt 2>&1"
Pop-Location
Push-Location (Split-Path -Parent $full)
& cmd.exe /c "chcp 65001 >nul & `"$root\build\minisharp.exe`" `"$full`" > `"$dir\ms.txt`" 2>&1"
Pop-Location

$net = [IO.File]::ReadAllText("$dir\net.txt").Replace("`r`n", "`n")
$ms = [IO.File]::ReadAllText("$dir\ms.txt").Replace("`r`n", "`n")
if ($net -eq $ms) { Write-Host "$name`: IDENTYCZNE z .NET"; exit 0 }
Write-Host "$name`: ROZNICE (build\net\$name\net.txt i ms.txt):"
& 'C:\msys64\usr\bin\diff.exe' --strip-trailing-cr "$dir\net.txt" "$dir\ms.txt" | Select-Object -First 30
exit 1
