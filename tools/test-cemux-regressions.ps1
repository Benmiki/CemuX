#requires -Version 7.2
param([string]$OutputDirectory=(Join-Path $PSScriptRoot '../build-regression'),[string]$Executable='')
$ErrorActionPreference='Stop'
$source=Split-Path $PSScriptRoot
$out=[IO.Path]::GetFullPath($OutputDirectory)
[void][IO.Directory]::CreateDirectory($out)
if(!(Get-Command cl.exe -ErrorAction SilentlyContinue)){
    $vswhere=Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
    $vs=& $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if(!$vs){throw 'Visual Studio C++ x64 tools are required'}
    $vars=& $env:ComSpec /d /s /c "`"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul && set"
    foreach($line in $vars){if($line -match '^([^=]+)=(.*)$'){[Environment]::SetEnvironmentVariable($Matches[1],$Matches[2])}}
}
Push-Location $out
try{
    foreach($test in 'game-policies','ranges-test','protocol-tests','home-channel-test'){
        & cl.exe /nologo /O2 /MT /EHsc /std:c++20 /W4 /DNOMINMAX "/I$source/src" "/I$source/externals/double-shot/private-source" `
            "$source/tools/regression/$test.cpp" "/Fe:$test.exe" crypt32.lib *> "$test-build.log"
        if($LASTEXITCODE){Get-Content "$test-build.log" -Tail 15;throw "Compile failed: $test"}
        & "./$test.exe" *> "$test-result.txt"
        if($LASTEXITCODE){Get-Content "$test-result.txt";throw "Regression failed: $test"}
        Get-Content "$test-result.txt"
    }
    if($Executable){
        foreach($argument in '--verify-automatic-controllers','--verify-gamepad-link-profile','--verify-recompiler-cancel'){
            $info=[Diagnostics.ProcessStartInfo]::new([IO.Path]::GetFullPath($Executable))
            $info.UseShellExecute=$false;$info.CreateNoWindow=$true;$info.WindowStyle='Hidden';$info.WorkingDirectory=$out
            $info.RedirectStandardOutput=$true;$info.RedirectStandardError=$true
            $info.Environment['DOUBLE_SHOT_ASSIGNMENT_TEST_DIR']="$out/allocator-data"
            $info.ArgumentList.Add($argument);$p=[Diagnostics.Process]::Start($info)
            $stdout=$p.StandardOutput.ReadToEndAsync();$stderr=$p.StandardError.ReadToEndAsync()
            if(!$p.WaitForExit(30000)){$p.Kill();throw 'Native executable check timed out'}
            [IO.File]::WriteAllText((Join-Path $out "$($argument.TrimStart('-')).txt"),$stdout.Result+$stderr.Result)
            if($p.ExitCode){throw "Native executable check failed: $argument"}
            Get-Content "$($argument.TrimStart('-')).txt" -Tail 1
        }
    }
    Write-Output 'PASS targeted source/native regression suite. This does not certify every game or physical controller.'
}finally{Pop-Location}
