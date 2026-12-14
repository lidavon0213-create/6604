$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot
$header = Get-Content -LiteralPath (Join-Path $projectRoot 'Include\YN2410_Control.h') -Raw
$control = Get-Content -LiteralPath (Join-Path $projectRoot 'Source\YN2410_Control.c') -Raw
$main = Get-Content -LiteralPath (Join-Path $projectRoot 'Source\main.c') -Raw

function Assert-Contains {
    param(
        [string]$Text,
        [string]$Pattern,
        [string]$Message
    )

    if ($Text -notmatch $Pattern) {
        throw $Message
    }
}

function Assert-NotContains {
    param(
        [string]$Text,
        [string]$Pattern,
        [string]$Message
    )

    if ($Text -match $Pattern) {
        throw $Message
    }
}

Assert-Contains $header 'RxFifoTest2_ValidReadCount' `
    'Experiment 2 must expose the count of normally drained packets.'
Assert-Contains $header 'RxFifoTest2_StatusAfterValidDrain' `
    'Experiment 2 must expose FIFO_STATUS after the valid drain.'
Assert-Contains $header 'RxFifoTest2_ValidReadData' `
    'Experiment 2 must retain all normally drained payloads.'
Assert-Contains $header 'RxFifoTest2_RxEventCount' `
    'Experiment 2 must expose the observed RX_DR event count.'
Assert-Contains $header 'RxFifoTest2_RxEventStatus' `
    'Experiment 2 must retain STATUS for each observed RX_DR event.'
Assert-Contains $header 'RxFifoTest2_RxEventFifoStatus' `
    'Experiment 2 must retain FIFO_STATUS for each observed RX_DR event.'
Assert-Contains $header 'RxFifoTest2_FillEndStatus' `
    'Experiment 2 must expose STATUS at the end of the fill phase.'
Assert-Contains $header 'RxFifoTest2_FillEndFifoStatus' `
    'Experiment 2 must expose FIFO_STATUS at the end of the fill phase.'

Assert-Contains $control 'RxFifoTest2_ValidReadCount\+\+' `
    'Experiment 2 must count every normal FIFO dequeue.'
Assert-Contains $control 'RxFifoTest2_StatusAfterValidDrain\s*=\s*YN2410_Read_FIFO_STATUS\(\)' `
    'Experiment 2 must capture FIFO_STATUS after normal draining.'
Assert-Contains $control 'radio_status\s*=\s*YN2410_Read_reg\(R_REGISTER \+ STATUS\)' `
    'The fill loop must read STATUS separately from FIFO_STATUS.'
Assert-Contains $control 'fifo_status\s*=\s*YN2410_Read_FIFO_STATUS\(\)' `
    'The fill loop must read FIFO_STATUS independently.'
Assert-Contains $control 'radio_status\s*&\s*RX_DR_MASK' `
    'The fill loop must detect STATUS.RX_DR.'
Assert-Contains $control 'fifo_status\s*&\s*RX_FIFO_FULL_MASK' `
    'The fill loop must stop when RX_FULL is observed.'
Assert-Contains $control 'YN2410_Write_reg\(W_REGISTER \+ STATUS, RX_DR_MASK\)' `
    'The fill loop must clear only RX_DR so later arrivals can be observed.'
Assert-Contains $control 'RxFifoTest2_RxEventCount\+\+' `
    'The fill loop must count each observed RX_DR event.'
Assert-Contains $control 'RxFifoTest2_FillEndStatus\s*=\s*radio_status' `
    'The fill loop must retain its final STATUS sample.'
Assert-Contains $control 'RxFifoTest2_FillEndFifoStatus\s*=\s*fifo_status' `
    'The fill loop must retain its final FIFO_STATUS sample.'

$validDrainStart = $control.IndexOf('Drain every valid')
if ($validDrainStart -lt 0) {
    throw 'Could not locate the normal-drain section.'
}
$validDrainEnd = $control.IndexOf('RxFifoTest2_StatusAfterValidDrain =', $validDrainStart)
if ($validDrainEnd -lt 0) {
    throw 'Could not locate the end of the normal-drain section.'
}
$validDrain = $control.Substring($validDrainStart, $validDrainEnd - $validDrainStart)
Assert-NotContains $validDrain 'YN2410_Get_RxFifo_Number' `
    'Normal fixed-length reads must not issue R_RX_PL_WID.'
Assert-Contains $validDrain 'RxFifoTest2_ValidReadWidth\[i\]\s*=\s*Rx_data_len' `
    'Normal reads must report the configured fixed payload length.'

$validReadPosition = $control.IndexOf('RxFifoTest2_ValidReadData[i]')
$forcedReadPosition = $control.IndexOf('RxFifoTest2_ForcedReadData[i]')
if (($validReadPosition -lt 0) -or ($forcedReadPosition -lt 0) -or
    ($validReadPosition -ge $forcedReadPosition)) {
    throw 'Normal FIFO reads must occur before forced empty reads.'
}

Assert-Contains $main 'ValidReadCount=%u' `
    'UART output must print the normal-drain packet count.'
Assert-Contains $main 'FillEndSTATUS=0x%02X' `
    'UART output must label the final STATUS sample unambiguously.'
Assert-Contains $main 'RxFifoTest_PrintStatus\("FillEndFIFO",\s*RxFifoTest2_FillEndFifoStatus\)' `
    'UART output must label the final FIFO_STATUS sample unambiguously.'
Assert-Contains $main 'RxEventCount=%u' `
    'UART output must print the observed RX_DR event count.'
Assert-Contains $main 'RxEvent\[%02u\] STATUS=0x%02X, FIFO_STATUS=0x%02X' `
    'UART output must print both register samples for every RX_DR event.'
Assert-Contains $main 'ValidRead\[%02u\] ReadLen=%u' `
    'UART output must identify the fixed read length without claiming it was queried.'
Assert-Contains $main 'ValidRead\[%02u\] Data=' `
    'UART output must print each normally drained payload.'
Assert-Contains $main 'AfterValidDrain' `
    'UART output must print FIFO_STATUS after normal draining.'

Write-Host 'PASS: RX FIFO test 2 source contract is satisfied.'
