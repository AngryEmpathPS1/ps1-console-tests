<#
  tools/picoports.ps1 - which COM port is which? The bridge Pico shows up in Windows as five COM ports. This lists every COM port with the name the device gives itself. It opens none of them.
    powershell -NoProfile -ExecutionPolicy Bypass -File tools/picoports.ps1
#>
$found = @(Get-PnpDevice -Class Ports -PresentOnly -ErrorAction SilentlyContinue | ForEach-Object {
  $name = (Get-PnpDeviceProperty -InstanceId $_.InstanceId -KeyName 'DEVPKEY_Device_BusReportedDeviceDesc' -ErrorAction SilentlyContinue).Data
  $com = if ($_.FriendlyName -match '(COM\d+)') { $Matches[1] } else { $_.FriendlyName }
  $use = switch ($name) { 'PSX SIO1' { 'console port 1' } 'PSX SIO1 B' { 'console port 2' } 'PSX SIO1 C' { 'console port 3 (leave it unused)' } 'PSX SIO1 D' { 'console port 4 (leave it unused)' } 'PSX relay' { 'two consoles joined, not needed here' } default { '' } }
  [pscustomobject]@{ Port = $com; Name = $name; Use = $use }
})
if ($found.Count) { $found | Sort-Object Name | Format-Table -AutoSize } else { Write-Host 'No COM port found: is the Pico plugged in, with a cable that carries data?' }
