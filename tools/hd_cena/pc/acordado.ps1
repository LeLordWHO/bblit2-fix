# mantém o PC acordado enquanto o gerar.bat roda (para sozinho quando aparece logs\pronto.txt, ou depois de 10 horas)
$sig = '[DllImport("kernel32.dll")] public static extern uint SetThreadExecutionState(uint f);'
$k = Add-Type -MemberDefinition $sig -Name Acordado -Namespace B4 -PassThru
$fim = Join-Path $PSScriptRoot '..\logs\pronto.txt'
$limite = (Get-Date).AddHours(10)
while (-not (Test-Path $fim) -and (Get-Date) -lt $limite) {
    $k::SetThreadExecutionState(0x80000001) | Out-Null
    Start-Sleep -Seconds 30
}
$k::SetThreadExecutionState(0x80000000) | Out-Null
