initd.spawn_io_server{
   channel=0,
   master_prio=1,
   rx_prio=0,
   tx_prio=3,
   ttl_prio=0,
   has_ttl=0
}
initd.spawn_io_server{
   channel=3,
   master_prio=1,
   rx_prio=0,
   tx_prio=3,
   ttl_prio=3,
   has_ttl=1
}

initd.run{prio=1, exec="sbin/clockd", args={ "3" }}
initd.run{prio=1, exec="sbin/ptyd", args={ "3" }}
initd.run{prio=1, exec="sbin/marklind", args={ "3" }, env={
   MARKLIN_LOG_MASK="255"
}}
initd.run{prio=31, exec="sbin/idle"}
initd.run{prio=10, exec="bin/sh", args={}, stdio="/dev/ttyS0"}
-- initd.run{prio=10, exec="bin/tmux-lite", args={}, stdio="/dev/ttyS0"}
