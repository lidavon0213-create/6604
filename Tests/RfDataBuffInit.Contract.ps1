$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot
$main = Get-Content -LiteralPath (Join-Path $projectRoot 'Source\main.c') -Raw
$start = $main.IndexOf('void Rf_Data_Buff_Init(u8 *data_buff)')
if ($start -lt 0) {
    throw 'Rf_Data_Buff_Init was not found.'
}

$end = $main.IndexOf("`n}", $start)
if ($end -lt 0) {
    throw 'Rf_Data_Buff_Init end was not found.'
}

$function = $main.Substring($start, $end - $start)

for ($index = 0; $index -le 9; $index++) {
    if ($function -notmatch "data_buff\[$index\]\s*=\s*0x01") {
        throw "data_buff[$index] must remain fixed at 0x01."
    }
}

if ($function -notmatch 'data_buff\[10\]\s*=\s*\(send_data_cnt\s*&\s*0xFF\)') {
    throw 'data_buff[10] must carry the incrementing packet number.'
}

if ($function -notmatch 'data_buff\[11\]\s*=.*data_buff\[10\]') {
    throw 'data_buff[11] must be recalculated from bytes 0 through 10.'
}

if ($function -notmatch 'data_buff\[12\]\s*=\s*0x00') {
    throw 'data_buff[12] must be initialized to 0x00.'
}

Write-Host 'PASS: Rf_Data_Buff_Init packet format contract is satisfied.'
