.text
.global host
.type host, %function
host:
    adrp x16, host_callback
    ldr x16, [x16, :lo12:host_callback]
    br x16
