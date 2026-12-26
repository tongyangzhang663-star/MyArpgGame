# Export one or more DOCX files to PDF next to the source using hidden Word COM.
# Usage: pwsh -File Docs\tools\export_docx_pdf.ps1 -DocxPaths "a.docx","b.docx"
# (Used because the reportlab-based md_to_pdf_reportlab.py is unavailable in this environment;
#  the script only runs hidden Word automation, never shows a window or steals focus.)
param(
    [Parameter(Mandatory = $true)]
    [string[]]$DocxPaths
)

$ErrorActionPreference = 'Stop'
$resolved = @()
foreach ($p in $DocxPaths) {
    $full = [System.IO.Path]::GetFullPath($p)
    if (-not (Test-Path -LiteralPath $full)) { throw "DOCX not found: $full" }
    $resolved += $full
}

$word = $null
try {
    $word = New-Object -ComObject Word.Application
    $word.Visible = $false
    $word.DisplayAlerts = 0
    foreach ($src in $resolved) {
        $pdf = [System.IO.Path]::ChangeExtension($src, '.pdf')
        $doc = $word.Documents.Open($src, $false, $true)
        try {
            # 17 = wdExportFormatPDF
            $doc.ExportAsFixedFormat($pdf, 17)
        }
        finally {
            $doc.Close($false)
        }
        if (-not (Test-Path -LiteralPath $pdf)) { throw "PDF was not written: $pdf" }
        $info = Get-Item -LiteralPath $pdf
        Write-Output ("PDF: {0} ({1} bytes)" -f $pdf, $info.Length)
    }
}
finally {
    if ($word -ne $null) {
        try { $word.Quit() } catch { }
        [System.Runtime.InteropServices.Marshal]::ReleaseComObject($word) | Out-Null
    }
    [GC]::Collect()
    [GC]::WaitForPendingFinalizers()
}
