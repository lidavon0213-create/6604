$ErrorActionPreference = 'Stop'

$projectRoot = Split-Path -Parent $PSScriptRoot
$header = Get-Content -LiteralPath (Join-Path $projectRoot 'Include\YN2410_Control.h') -Raw
$control = Get-Content -LiteralPath (Join-Path $projectRoot 'Source\YN2410_Control.c') -Raw
$main = Get-Content -LiteralPath (Join-Path $projectRoot 'Source\main.c') -Raw

function Assert-Contains {
    param([string]$Text, [string]$Pattern, [string]$Message)
    if ($Text -notmatch $Pattern) { throw $Message }
}

Assert-Contains $header '#define TX_DIAGNOSTIC_TEST 1' `
    'The transmitter diagnostic build must be enabled.'
Assert-Contains $header '#define TX_DIAGNOSTIC_PACKET_COUNT 8' `
    'The diagnostic must cover all eight test packets.'
Assert-Contains $main '#define Rx_mode 0' `
    'This build must start the radio in TX mode.'
Assert-Contains $main '#define demo_debug 0' `
    'Legacy RX FIFO debug operations must be disabled during TX diagnostics.'

Assert-Contains $control 'void YN2410_TxDiagnostic_Send\(u8 packet_index\)' `
    'A dedicated instrumented send path is required.'
Assert-Contains $control 'TxDiag_FifoBeforeWrite\[packet_index\].*YN2410_Read_FIFO_STATUS' `
    'Each attempt must capture FIFO_STATUS before writing its payload.'
Assert-Contains $control 'TxDiag_FifoAfterWrite\[packet_index\].*YN2410_Read_FIFO_STATUS' `
    'Each attempt must prove that the payload entered TX FIFO.'
Assert-Contains $control 'TxDiag_StatusAfterWait\[packet_index\].*YN2410_Read_reg\(R_REGISTER \+ STATUS\)' `
    'Each attempt must capture STATUS after waiting for the IRQ.'
Assert-Contains $control 'TxDiag_FifoAfterWait\[packet_index\].*YN2410_Read_FIFO_STATUS' `
    'Each attempt must capture TX FIFO state after the send wait.'
Assert-Contains $control '(?s)while \(wait_count <= iqr_cnt\).*?YN2410_Read_FIFO_STATUS\(\).*?TX_FIFO_EMPTY_MASK' `
    'The timed wait must use TX_EMPTY instead of the possibly stale IRQ pin.'
Assert-Contains $control 'YN2410_TxDiagnostic_ClearAllIrq\(\)' `
    'The diagnostic must clear STATUS and IRQ_RPD together.'
Assert-Contains $control 'irq_data\[4\]\s*=\s*0xFF' `
    'The diagnostic clear must include IRQ_RPD byte 4.'
Assert-Contains $control 'irq_data\[5\]\s*=\s*0xFF' `
    'The diagnostic clear must include IRQ_RPD byte 5.'
Assert-Contains $control 'TxDiag_IrqRpd4AfterWait\[packet_index\]\s*=\s*irq_data\[4\]' `
    'Each attempt must retain IRQ_RPD byte 4 before clearing it.'
Assert-Contains $control 'TxDiag_IrqRpd5AfterWait\[packet_index\]\s*=\s*irq_data\[5\]' `
    'Each attempt must retain IRQ_RPD byte 5 before clearing it.'
Assert-Contains $main 'TX_DS_MASK' `
    'The diagnostic output must decode TX_DS without using it as the wait condition.'
Assert-Contains $main 'MAX_RT_MASK' `
    'The diagnostic output must decode MAX_RT separately from TX_DS.'
Assert-Contains $control 'TX_FIFO_EMPTY_MASK' `
    'The diagnostic must verify that TX FIFO became empty.'
Assert-Contains $control 'TxDiag_Data\[packet_index\]\[i\].*Rf_data_buff\[i\]' `
    'The exact payload submitted for each attempt must be retained.'

Assert-Contains $main 'for \(i = 0; i < TX_DIAGNOSTIC_PACKET_COUNT; i\+\+\)' `
    'The transmitter must execute exactly the configured number of attempts.'
Assert-Contains $main 'YN2410_TxDiagnostic_Send\(i\)' `
    'The TX loop must use the instrumented send path.'
Assert-Contains $main '(?s)std_delayms\(5\).*?TxDiag_FifoAfterGap\[i\]\s*=\s*YN2410_Read_FIFO_STATUS\(\)' `
    'The TX loop must capture FIFO_STATUS again after the five millisecond gap.'
Assert-Contains $main 'TxDiagnostic_PrintResult\(\)' `
    'UART reporting must occur after the timed send sequence.'
Assert-Contains $main 'TX_DS=%u, MAX_RT=%u, TX_EMPTY=%u' `
    'UART output must decode all three completion indicators.'
Assert-Contains $main 'IRQ_RPD4=0x%02X, IRQ_RPD5=0x%02X' `
    'UART output must identify the internal interrupt source.'
Assert-Contains $main 'AfterGap FIFO=0x%02X' `
    'UART output must show whether the payload left TX FIFO during the gap.'

Write-Host 'PASS: TX diagnostic source contract is satisfied.'
