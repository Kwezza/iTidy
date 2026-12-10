$pipe = [IO.Pipes.NamedPipeClientStream]::new(
    '.', 'WinUAE', [IO.Pipes.PipeDirection]::InOut,
    [IO.Pipes.PipeOptions]::Asynchronous
)
try {
    $pipe.Connect(2000)
    $command = [Text.Encoding]::ASCII.GetBytes("EVT SPC_SOFTRESET 1`0")
    $pipe.Write($command, 0, $command.Length)
    $buffer = [byte[]]::new(256)
    $reply = $pipe.ReadAsync($buffer, 0, $buffer.Length)
    if (-not $reply.Wait(3000)) {
        throw 'WinUAE did not reply. Check the emulator before retrying.'
    }
} finally {
    $pipe.Dispose()
}