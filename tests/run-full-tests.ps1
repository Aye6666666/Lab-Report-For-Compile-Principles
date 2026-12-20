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
$caseDirectory = Join-Path $PSScriptRoot "full\cases"
$compiler = Join-Path $projectRoot "compiler.exe"
$buildDirectory = Join-Path $env:PUBLIC "Documents\ShoppingBillBuild\compiler"
$captureDirectory = Join-Path $env:PUBLIC "Documents\ShoppingBillBuild\captures"
$utf8WithoutBom = New-Object System.Text.UTF8Encoding($false)

function Resolve-Tool {
    param(
        [Parameter(Mandatory = $true)][string[]]$Names,
        [string]$WingetFile
    )

    foreach ($name in $Names) {
        $command = Get-Command $name -ErrorAction SilentlyContinue
        if ($command) { return $command.Source }
    }

    if ($WingetFile) {
        $packages = Join-Path $env:LOCALAPPDATA "Microsoft\WinGet\Packages"
        if (Test-Path -LiteralPath $packages) {
            $match = Get-ChildItem -LiteralPath $packages -Filter $WingetFile -File -Recurse -ErrorAction SilentlyContinue |
                Select-Object -First 1
            if ($match) { return $match.FullName }
        }
    }

    throw "Required tool not found: $($Names -join ' or ')"
}

function Invoke-BuildCommand {
    param(
        [Parameter(Mandatory = $true)][string]$Command,
        [Parameter(Mandatory = $true)][string[]]$Arguments
    )

    & $Command @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Build command failed with exit code $LASTEXITCODE`: $Command $($Arguments -join ' ')"
    }
}

if (-not $SkipBuild) {
    $bison = Resolve-Tool -Names @("win_bison") -WingetFile "win_bison.exe"
    $flex = Resolve-Tool -Names @("win_flex") -WingetFile "win_flex.exe"
    $msysGcc = Join-Path $env:SystemDrive "msys64\ucrt64\bin\gcc.exe"
    $gcc = if (Test-Path -LiteralPath $msysGcc) {
        $msysGcc
    } else {
        Resolve-Tool -Names @("gcc")
    }
    $originalProcessPath = $env:Path
    $originalTemp = $env:TEMP
    $originalTmp = $env:TMP
    $env:Path = "$(Split-Path -Parent $gcc);$env:Path"

    New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
    $buildSources = @(
        "parser.y", "lexer.l", "ast.h", "ast.c", "semantic.h", "semantic.c",
        "symtab.h", "symtab.c", "executor.h", "executor.c", "main.c"
    )
    foreach ($source in $buildSources) {
        Copy-Item -LiteralPath (Join-Path $projectRoot $source) -Destination $buildDirectory -Force
    }
    $env:TEMP = $buildDirectory
    $env:TMP = $buildDirectory

    Push-Location $buildDirectory
    try {
        Invoke-BuildCommand $bison @("-d", "-o", "parser.tab.c", "parser.y")
        Invoke-BuildCommand $flex @("--outfile=lex.yy.c", "lexer.l")
        Invoke-BuildCommand $gcc @(
            "-std=gnu11",
            "parser.tab.c", "lex.yy.c", "ast.c", "semantic.c", "symtab.c", "executor.c", "main.c",
            "-o", "compiler.exe", "-lm"
        )
        Copy-Item -LiteralPath (Join-Path $buildDirectory "compiler.exe") -Destination $compiler -Force
    }
    finally {
        Pop-Location
        $env:Path = $originalProcessPath
        $env:TEMP = $originalTemp
        $env:TMP = $originalTmp
    }
}

if (-not (Test-Path -LiteralPath $compiler -PathType Leaf)) {
    throw "Compiler executable not found: $compiler. Run without -SkipBuild first."
}

New-Item -ItemType Directory -Force -Path $ReportDirectory | Out-Null
New-Item -ItemType Directory -Force -Path $captureDirectory | Out-Null

# T05-T08 expose the branch or loop result as the billed quantity.
function Get-AppleBillPattern {
    param([int]$Qty, [string]$Amount)

    $lines = @(
        "Shopping bill"
        "Apple | unit 2.5 | qty $Qty | discount 0% | line $Amount"
        "Subtotal: $Amount"
        "Tax (0%): 0.00"
        "Total: $Amount"
        "Analysis and execution successful."
    )
    return '\A' + (($lines | ForEach-Object { [regex]::Escape($_) }) -join '\r?\n') + '\z'
}

$testCases = @(
    [pscustomobject]@{ Id="T01"; Name="Integer declaration"; File="T01-valid-int-declaration.txt"; Category="Valid"; Ast=$false; Exit=0; Pattern="Analysis and execution successful\."; Expected="Valid integer declaration is analysed and executed"; Handling="No error" }
    [pscustomobject]@{ Id="T02"; Name="Float declaration"; File="T02-valid-float-declaration.txt"; Category="Valid"; Ast=$false; Exit=0; Pattern="Analysis and execution successful\."; Expected="Valid float declaration is analysed and executed"; Handling="No error" }
    [pscustomobject]@{ Id="T03"; Name="Complex expression precedence"; File="T03-valid-complex-expression.txt"; Category="Valid/AST"; Ast=$true; Exit=0; Pattern='\(- \(\* \(\+ \(int 3\) \(int 2\)\) \(float 1\.5\)\) \(/ \(float 4\) \(int 2\)\)\)'; Expected="AST proves parentheses, multiplication/division, then subtraction precedence"; Handling="No error; AST inspected" }
    [pscustomobject]@{ Id="T04"; Name="Bill calculation"; File="T04-valid-bill-statements.txt"; Category="Valid/Execution"; Ast=$false; Exit=0; Pattern="Total: 7\.16"; Expected="Execute item, 10% discount and 6% tax; print total 7.16"; Handling="No error; monetary result checked" }
    [pscustomobject]@{ Id="T05"; Name="If/else execution"; File="T05-valid-if-else.txt"; Category="Valid/Execution"; Ast=$false; Exit=0; Pattern=(Get-AppleBillPattern 2 "5.00"); Expected="First if reduces qty to 2, then else selects 0% discount. Total 5.00"; Handling="No error; quantity and discount checked on bill" }
    [pscustomobject]@{ Id="T06"; Name="While execution"; File="T06-valid-while.txt"; Category="Valid/Execution"; Ast=$false; Exit=0; Pattern=(Get-AppleBillPattern 3 "7.50"); Expected="Three iterations add one apple each. Qty 3, total 7.50"; Handling="No error; loop count checked on bill" }
    [pscustomobject]@{ Id="T07"; Name="Nested conditional execution"; File="T07-valid-nested-if.txt"; Category="Valid/Execution"; Ast=$false; Exit=0; Pattern=(Get-AppleBillPattern 2 "5.00"); Expected="Both conditions hold, reducing qty from 3 to 2. Total 5.00"; Handling="No error; nested assignment checked on bill" }
    [pscustomobject]@{ Id="T08"; Name="Nested loop execution"; File="T08-valid-nested-loop.txt"; Category="Valid/Execution"; Ast=$false; Exit=0; Pattern=(Get-AppleBillPattern 4 "10.00"); Expected="Two outer iterations with two inner iterations each. Qty 4, total 10.00"; Handling="No error; cumulative inner loop count checked on bill" }
    [pscustomobject]@{ Id="T09"; Name="Invalid character"; File="T09-lex-invalid-character.txt"; Category="Lexical error"; Ast=$false; Exit=1; Pattern="Lexical error.*invalid character.*@"; Expected="Reject invalid @ character"; Handling="Reports line, column and offending character" }
    [pscustomobject]@{ Id="T10"; Name="Unterminated string"; File="T10-lex-unterminated-string.txt"; Category="Lexical error"; Ast=$false; Exit=1; Pattern="Lexical error.*unterminated string"; Expected="Reject unterminated string"; Handling="Reports line, column and token text" }
    [pscustomobject]@{ Id="T11"; Name="Invalid identifier"; File="T11-lex-invalid-identifier.txt"; Category="Lexical error"; Ast=$false; Exit=1; Pattern="Lexical error.*invalid identifier.*2abc"; Expected="Reject identifier beginning with a digit"; Handling="Reports line, column and invalid identifier" }
    [pscustomobject]@{ Id="T12"; Name="Integer overflow"; File="T12-lex-integer-overflow.txt"; Category="Lexical error"; Ast=$false; Exit=1; Pattern="Lexical error.*integer literal out of range"; Expected="Reject out-of-range integer"; Handling="Reports line, column and literal" }
    [pscustomobject]@{ Id="T13"; Name="Missing semicolon"; File="T13-syntax-missing-semicolon.txt"; Category="Syntax error"; Ast=$false; Exit=1; Pattern="At end of input: syntax error"; Expected="Reject declaration without semicolon"; Handling="Reports unexpected end of input" }
    [pscustomobject]@{ Id="T14"; Name="Mismatched parenthesis"; File="T14-syntax-mismatched-parenthesis.txt"; Category="Syntax error"; Ast=$false; Exit=1; Pattern="syntax error.*unexpected"; Expected="Reject if condition with missing right parenthesis"; Handling="Reports line, column and unexpected token" }
    [pscustomobject]@{ Id="T15"; Name="Incomplete expression"; File="T15-syntax-incomplete-expression.txt"; Category="Syntax error"; Ast=$false; Exit=1; Pattern="syntax error.*unexpected ';'"; Expected="Reject expression missing right operand"; Handling="Reports line, column and unexpected semicolon" }
    [pscustomobject]@{ Id="T16"; Name="Undeclared variable"; File="T16-semantic-undeclared-variable.txt"; Category="Semantic error"; Ast=$false; Exit=1; Pattern="Semantic error.*undeclared variable 'qty'"; Expected="Reject assignment to undeclared variable"; Handling="Reports line, column and variable name" }
    [pscustomobject]@{ Id="T17"; Name="Duplicate declaration"; File="T17-semantic-duplicate-declaration.txt"; Category="Semantic error"; Ast=$false; Exit=1; Pattern="Semantic error.*duplicate declaration of 'qty'"; Expected="Reject duplicate variable declaration"; Handling="Reports line, column and variable name" }
    [pscustomobject]@{ Id="T18"; Name="Incompatible assignment"; File="T18-semantic-incompatible-assignment.txt"; Category="Semantic error"; Ast=$false; Exit=1; Pattern="Semantic error.*cannot assign float to int variable 'qty'"; Expected="Reject float assignment to int variable"; Handling="Reports source and target types" }
    [pscustomobject]@{ Id="T19"; Name="Non-boolean condition"; File="T19-semantic-nonboolean-condition.txt"; Category="Semantic error"; Ast=$false; Exit=1; Pattern="Semantic error.*if condition must be bool, got int"; Expected="Reject integer as if condition"; Handling="Reports required and actual types" }
    [pscustomobject]@{ Id="T20"; Name="Invalid item quantity"; File="T20-semantic-invalid-quantity.txt"; Category="Semantic error"; Ast=$false; Exit=1; Pattern="Semantic error.*item quantity must be int"; Expected="Reject floating-point item quantity"; Handling="Reports quantity type requirement" }
    [pscustomobject]@{ Id="T21"; Name="Negative constant price"; File="T21-semantic-negative-price.txt"; Category="Semantic error"; Ast=$false; Exit=1; Pattern="Semantic error.*item price cannot be negative"; Expected="Reject negative constant item price"; Handling="Reports invalid price range before execution" }
    [pscustomobject]@{ Id="T22"; Name="Zero constant quantity"; File="T22-semantic-zero-quantity.txt"; Category="Semantic error"; Ast=$false; Exit=1; Pattern="Semantic error.*item quantity must be greater than zero"; Expected="Reject zero constant item quantity"; Handling="Reports invalid quantity range before execution" }
    [pscustomobject]@{ Id="T23"; Name="Invalid constant discount"; File="T23-semantic-invalid-discount.txt"; Category="Semantic error"; Ast=$false; Exit=1; Pattern="Semantic error.*item discount must be between 0 and 1"; Expected="Reject discount greater than 1"; Handling="Reports invalid discount range before execution" }
    [pscustomobject]@{ Id="T24"; Name="Invalid constant tax"; File="T24-semantic-invalid-tax.txt"; Category="Semantic error"; Ast=$false; Exit=1; Pattern="Semantic error.*tax rate must be between 0 and 1"; Expected="Reject tax rate greater than 1"; Handling="Reports invalid tax range before execution" }
    [pscustomobject]@{ Id="T25"; Name="Runtime division by zero"; File="T25-runtime-division-by-zero.txt"; Category="Runtime error"; Ast=$false; Exit=1; Pattern="Runtime error.*division or remainder by zero"; Expected="Reject division by a variable whose runtime value is zero"; Handling="Executor reports source location and runtime cause" }
    [pscustomobject]@{ Id="T26"; Name="Runtime integer overflow"; File="T26-runtime-integer-overflow.txt"; Category="Runtime error"; Ast=$false; Exit=1; Pattern="Runtime error.*integer overflow"; Expected="Reject overflowing 64-bit integer addition"; Handling="Executor reports source location and overflow" }
    [pscustomobject]@{ Id="T27"; Name="Runtime variable price range"; File="T27-runtime-negative-variable-price.txt"; Category="Runtime error"; Ast=$false; Exit=1; Pattern="Runtime error.*price must be nonnegative"; Expected="Reject negative price obtained from a variable"; Handling="Executor validates values unavailable to constant analysis" }
)

$results = foreach ($testCase in $testCases) {
    $sourcePath = Join-Path $caseDirectory $testCase.File
    $stdoutPath = Join-Path $captureDirectory ($testCase.Id + ".stdout.txt")
    $stderrPath = Join-Path $captureDirectory ($testCase.Id + ".stderr.txt")
    $savedErrorActionPreference = $ErrorActionPreference
    $ErrorActionPreference = "Continue"
    try {
        if ($testCase.Ast) {
            & $compiler "--ast" $sourcePath 1> $stdoutPath 2> $stderrPath
        } else {
            & $compiler $sourcePath 1> $stdoutPath 2> $stderrPath
        }
        $actualExit = $LASTEXITCODE
    }
    finally {
        $ErrorActionPreference = $savedErrorActionPreference
    }
    $stdoutText = if (Test-Path -LiteralPath $stdoutPath) { Get-Content -Raw -LiteralPath $stdoutPath } else { "" }
    $stderrText = if (Test-Path -LiteralPath $stderrPath) { Get-Content -Raw -LiteralPath $stderrPath } else { "" }
    $actualOutput = ($stdoutText + [Environment]::NewLine + $stderrText).Trim()
    $messageMatched = $actualOutput -match $testCase.Pattern
    $passed = ($actualExit -eq $testCase.Exit) -and $messageMatched

    [pscustomobject]@{
        Id = $testCase.Id
        Category = $testCase.Category
        Test = $testCase.Name
        InputFile = "tests/full/cases/$($testCase.File)"
        Expected = "$($testCase.Expected); exit $($testCase.Exit)"
        Actual = "Exit $actualExit`: " + ($actualOutput -replace "`r?`n", " | ")
        ErrorHandling = $testCase.Handling
        Result = if ($passed) { "PASS" } else { "FAIL" }
    }
}

$csvPath = Join-Path $ReportDirectory "full-test-report.csv"
$markdownPath = Join-Path $ReportDirectory "full-test-report.md"
$results | Export-Csv -LiteralPath $csvPath -NoTypeInformation -Encoding UTF8

function Escape-MarkdownCell {
    param([AllowEmptyString()][string]$Text)
    return (($Text -replace '\|', '\|') -replace "`r?`n", "<br>")
}

$passedCount = @($results | Where-Object Result -eq "PASS").Count
$failedCount = @($results | Where-Object Result -eq "FAIL").Count
$markdown = New-Object System.Collections.Generic.List[string]
$markdown.Add("# Full Compiler Test Report")
$markdown.Add("")
$markdown.Add("Generated: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')")
$markdown.Add("")
$markdown.Add("Result: **$passedCount passed, $failedCount failed, $($results.Count) total**")
$markdown.Add("")
$markdown.Add("Scope: lexical analysis, syntax analysis, AST construction, semantic analysis, execution and error handling.")
$markdown.Add("")
$markdown.Add("| ID | Category | Test | Input file | Expected | Actual | Error handling outcome | Result |")
$markdown.Add("|---|---|---|---|---|---|---|---|")
foreach ($result in $results) {
    $markdown.Add("| $($result.Id) | $(Escape-MarkdownCell $result.Category) | $(Escape-MarkdownCell $result.Test) | ``$($result.InputFile)`` | $(Escape-MarkdownCell $result.Expected) | $(Escape-MarkdownCell $result.Actual) | $(Escape-MarkdownCell $result.ErrorHandling) | **$($result.Result)** |")
}
$markdown.Add("")
$markdown.Add("Full captured output for every case is available in `full-test-report.csv`.")
[System.IO.File]::WriteAllLines($markdownPath, $markdown, $utf8WithoutBom)

$results | Format-Table Id, Category, Test, Result -AutoSize
Write-Host ""
Write-Host "Reports:"
Write-Host "  $markdownPath"
Write-Host "  $csvPath"
Write-Host "Summary: $passedCount passed, $failedCount failed"

if ($failedCount -gt 0) { exit 1 }
exit 0
