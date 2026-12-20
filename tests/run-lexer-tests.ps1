[CmdletBinding()]
param(
    [switch]$SkipBuild,
    [string]$ReportDirectory
)

$ErrorActionPreference = "Stop"
if ([string]::IsNullOrWhiteSpace($ReportDirectory)) {
    $ReportDirectory = Join-Path $PSScriptRoot "results"
}
$projectRoot = Split-Path -Parent $PSScriptRoot
$buildDirectory = Join-Path $env:PUBLIC "Documents\ShoppingBillBuild\lexer"
$caseDirectory = Join-Path $buildDirectory "cases"
$lexerExecutable = Join-Path $buildDirectory "lexer_test.exe"
$utf8WithoutBom = New-Object System.Text.UTF8Encoding($false)

function Assert-Command {
    param([Parameter(Mandatory = $true)][string]$Name)

    if (-not (Get-Command $Name -ErrorAction SilentlyContinue)) {
        throw "Required command '$Name' was not found in PATH."
    }
}

function Invoke-NativeCommand {
    param(
        [Parameter(Mandatory = $true)][string]$Command,
        [Parameter(Mandatory = $true)][string[]]$Arguments
    )

    & $Command @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed with exit code $LASTEXITCODE`: $Command $($Arguments -join ' ')"
    }
}

if (-not $SkipBuild) {
    $wingetPackage = Join-Path $env:LOCALAPPDATA "Microsoft\WinGet\Packages\WinFlexBison.win_flex_bison_Microsoft.Winget.Source_8wekyb3d8bbwe"
    $bison = Join-Path $wingetPackage "win_bison.exe"
    $flex = Join-Path $wingetPackage "win_flex.exe"
    $gcc = Join-Path $env:SystemDrive "msys64\ucrt64\bin\gcc.exe"

    if (-not (Test-Path -LiteralPath $bison)) { Assert-Command "bison"; $bison = "bison" }
    if (-not (Test-Path -LiteralPath $flex)) { Assert-Command "flex"; $flex = "flex" }
    if (-not (Test-Path -LiteralPath $gcc)) { Assert-Command "gcc"; $gcc = "gcc" }
    $originalProcessPath = $env:Path
    $originalTemp = $env:TEMP
    $originalTmp = $env:TMP
    $gccDirectory = if (Test-Path -LiteralPath $gcc) { Split-Path -Parent $gcc } else { $null }
    if ($gccDirectory) { $env:Path = "$gccDirectory;$env:Path" }

    New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot "lexer\lexer_tokens.y") -Destination $buildDirectory -Force
    Copy-Item -LiteralPath (Join-Path $projectRoot "lexer.l") -Destination $buildDirectory -Force
    Copy-Item -LiteralPath (Join-Path $projectRoot "lexer_test.c") -Destination $buildDirectory -Force
    $env:TEMP = $buildDirectory
    $env:TMP = $buildDirectory

    Push-Location $buildDirectory
    try {
        Invoke-NativeCommand $bison @(
            "-d",
            "-o", "parser.tab.c",
            "lexer_tokens.y"
        )
        Invoke-NativeCommand $flex @(
            "--outfile=lex.yy.c",
            "lexer.l"
        )
        Invoke-NativeCommand $gcc @(
            "-std=gnu11",
            "-I", ".",
            "lex.yy.c",
            "lexer_test.c",
            "-o", "lexer_test.exe"
        )
    }
    finally {
        Pop-Location
        $env:Path = $originalProcessPath
        $env:TEMP = $originalTemp
        $env:TMP = $originalTmp
    }
}

if (-not (Test-Path -LiteralPath $lexerExecutable -PathType Leaf)) {
    throw "Lexer test executable not found: $lexerExecutable. Run without -SkipBuild first."
}

New-Item -ItemType Directory -Force -Path $caseDirectory, $ReportDirectory | Out-Null

# These are lexer tests only. Syntactically invalid text may still be a valid
# lexer case when every character can be tokenized.
$testCases = @(
    [pscustomobject]@{ Id="T01"; Name="simple integer declaration"; Input="int qty = 3;"; ExpectedErrors=0; ExpectedMessage=$null }
    [pscustomobject]@{ Id="T02"; Name="floating-point declaration"; Input="float price = 2.50;"; ExpectedErrors=0; ExpectedMessage=$null }
    [pscustomobject]@{ Id="T03"; Name="arithmetic and parentheses"; Input="float total = (3 + 2) * 1.5;"; ExpectedErrors=0; ExpectedMessage=$null }
    [pscustomobject]@{ Id="T04"; Name="item statement and string"; Input='item("Apple", 2.50, 3, 0.10);'; ExpectedErrors=0; ExpectedMessage=$null }
    [pscustomobject]@{ Id="T05"; Name="tax and print keywords"; Input="tax(0.06); print_bill();"; ExpectedErrors=0; ExpectedMessage=$null }
    [pscustomobject]@{ Id="T06"; Name="comparison and logical AND"; Input="if (qty > 0 && qty != 2) { qty = qty - 1; }"; ExpectedErrors=0; ExpectedMessage=$null }
    [pscustomobject]@{ Id="T07"; Name="while loop"; Input="while (qty > 0) { qty = qty - 1; }"; ExpectedErrors=0; ExpectedMessage=$null }
    [pscustomobject]@{ Id="T08"; Name="nested control flow"; Input="if (qty >= 1) { while (qty <= 3) { qty = qty + 1; } }"; ExpectedErrors=0; ExpectedMessage=$null }
    [pscustomobject]@{ Id="T09"; Name="single-line comment"; Input="// ignored comment`nint rest = 1;"; ExpectedErrors=0; ExpectedMessage=$null }
    [pscustomobject]@{ Id="T10"; Name="identifier forms"; Input="int _qty2 = 10; float price2 = 1.0;"; ExpectedErrors=0; ExpectedMessage=$null }
    [pscustomobject]@{ Id="T11"; Name="all two-character operators"; Input="a <= b >= c == d != e && f || g;"; ExpectedErrors=0; ExpectedMessage=$null }
    [pscustomobject]@{ Id="T12"; Name="unary and remainder operators"; Input="int rest = -10 % +3; if (!rest) { rest = 0; }"; ExpectedErrors=0; ExpectedMessage=$null }
    [pscustomobject]@{ Id="T13"; Name="invalid at sign"; Input="int qty = 3 @ 2;"; ExpectedErrors=1; ExpectedMessage="invalid character" }
    [pscustomobject]@{ Id="T14"; Name="unterminated string"; Input='item("Apple, 2.50, 3, 0.10);'; ExpectedErrors=1; ExpectedMessage="unterminated string" }
    [pscustomobject]@{ Id="T15"; Name="identifier beginning with digits"; Input="int 2abc = 5;"; ExpectedErrors=1; ExpectedMessage="invalid identifier" }
    [pscustomobject]@{ Id="T16"; Name="integer literal out of range"; Input="int big = 99999999999999999999;"; ExpectedErrors=1; ExpectedMessage="integer literal out of range" }
    [pscustomobject]@{ Id="T17"; Name="invalid hash sign"; Input="float price = 1.5 # 2;"; ExpectedErrors=1; ExpectedMessage="invalid character" }
    [pscustomobject]@{ Id="T18"; Name="multiple lexical errors"; Input="int 9abc = 1 @ 2 # 3;"; ExpectedErrors=3; ExpectedMessage="invalid identifier" }
)

$results = foreach ($testCase in $testCases) {
    $inputPath = Join-Path $caseDirectory ($testCase.Id + ".txt")
    [System.IO.File]::WriteAllText($inputPath, $testCase.Input + [Environment]::NewLine, $utf8WithoutBom)

    # Merge the two streams before Windows PowerShell 5.1 can turn expected
    # diagnostics into terminating errors or reorder them relative to tokens.
    Push-Location -LiteralPath $buildDirectory
    try {
        $outputLines = & cmd.exe /d /c ".\lexer_test.exe cases\$($testCase.Id).txt 2>&1"
        $processExitCode = $LASTEXITCODE
    }
    finally {
        Pop-Location
    }
    $actualOutput = $outputLines -join [Environment]::NewLine
    $countMatch = [regex]::Match($actualOutput, 'Lexical analysis finished: (\d+) error\(s\) found\.')
    $actualErrors = if ($countMatch.Success) { [int]$countMatch.Groups[1].Value } else { $null }
    $messageMatched = if ($testCase.ExpectedMessage) {
        $actualOutput -match [regex]::Escape($testCase.ExpectedMessage)
    } else {
        $true
    }
    $passed = ($processExitCode -eq 0) -and
              ($null -ne $actualErrors) -and
              ($actualErrors -eq $testCase.ExpectedErrors) -and
              $messageMatched

    [pscustomobject]@{
        Id = $testCase.Id
        Test = $testCase.Name
        Input = $testCase.Input -replace "`r?`n", "\\n"
        Expected = if ($testCase.ExpectedErrors -eq 0) {
            "0 lexical errors"
        } else {
            "$($testCase.ExpectedErrors) lexical error(s); contains '$($testCase.ExpectedMessage)'"
        }
        Actual = if ($null -eq $actualErrors) {
            "No summary found (exit $processExitCode)"
        } else {
            "$actualErrors lexical error(s) (exit $processExitCode)"
        }
        Result = if ($passed) { "PASS" } else { "FAIL" }
        Output = $actualOutput -replace "`r?`n", " | "
    }
}

$csvPath = Join-Path $ReportDirectory "lexer-report.csv"
$markdownPath = Join-Path $ReportDirectory "lexer-report.md"
$results | Export-Csv -LiteralPath $csvPath -NoTypeInformation -Encoding UTF8

function Escape-MarkdownCell {
    param([AllowEmptyString()][string]$Text)
    return (($Text -replace '\|', '\|') -replace "`r?`n", "<br>")
}

$passedCount = @($results | Where-Object Result -eq "PASS").Count
$failedCount = @($results | Where-Object Result -eq "FAIL").Count
$markdown = New-Object System.Collections.Generic.List[string]
$markdown.Add("# Lexer Test Report")
$markdown.Add("")
$markdown.Add("Generated: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')")
$markdown.Add("")
$markdown.Add("Result: **$passedCount passed, $failedCount failed, $($results.Count) total**")
$markdown.Add("")
$markdown.Add("> Scope: lexical analysis only. A PASS does not mean parser or semantic analysis passed.")
$markdown.Add("")
$markdown.Add("| ID | Test | Input | Expected | Actual | Result |")
$markdown.Add("|---|---|---|---|---|---|")
foreach ($result in $results) {
    $markdown.Add("| $(Escape-MarkdownCell $result.Id) | $(Escape-MarkdownCell $result.Test) | ``$(Escape-MarkdownCell $result.Input)`` | $(Escape-MarkdownCell $result.Expected) | $(Escape-MarkdownCell $result.Actual) | **$($result.Result)** |")
}
$markdown.Add("")
$markdown.Add("Full lexer output is available in `lexer-report.csv`.")
[System.IO.File]::WriteAllLines($markdownPath, $markdown, $utf8WithoutBom)

$results | Format-Table Id, Test, Expected, Actual, Result -AutoSize
Write-Host ""
Write-Host "Reports:"
Write-Host "  $markdownPath"
Write-Host "  $csvPath"
Write-Host "Summary: $passedCount passed, $failedCount failed"

if ($failedCount -gt 0) {
    exit 1
}
