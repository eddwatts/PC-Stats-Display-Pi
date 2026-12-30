#!/usr/bin/env python3
"""Synthetic, LAN-local test packets; a different identity each invocation."""
import argparse
import json
import socket
import time
import uuid

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("--interface", help="Optional local IPv4 source interface, e.g. 192.168.1.200")
    p.add_argument("--name",default="PI-TEST",help="Test friendly name (letters, digits, - and _)")
    p.add_argument("--count",type=int,default=0,help="Number of packets; 0 runs until Ctrl+C")
    args=p.parse_args()
    if not args.name or len(args.name)>36 or not all(c in "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_" for c in args.name):
        p.error("name must use 1-36 ASCII letters, digits, - or _")
    if args.count<0:
        p.error("count cannot be negative")
    machine=uuid.uuid4().hex
    session=uuid.uuid4().hex[:16]
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM,socket.IPPROTO_UDP) as sock:
        sock.setsockopt(socket.IPPROTO_IP,socket.IP_MULTICAST_TTL,1)
        if args.interface:
            sock.setsockopt(socket.IPPROTO_IP,socket.IP_MULTICAST_IF,socket.inet_aton(args.interface))
        print("Sending synthetic telemetry from",args.name,"to 239.255.77.77:47777")
        seq=0
        try:
            while args.count==0 or seq<args.count:
                data=dict(v=1,id=machine,session=session,seq=(seq+1)&0xffffffff,
                          utc_ms=int(time.time()*1000),name=args.name,cpu="Synthetic CPU",gpu="Synthetic GPU",
                          cv=0,gv=0,values=[500+seq%20,250,650,430,550,420,None,390],
                          faults=0,down_kib_s=1024,up_kib_s=128)
                payload=json.dumps(data,separators=(",",":"),ensure_ascii=True).encode("ascii")
                sock.sendto(payload,("239.255.77.77",47777))
                seq+=1
                if args.count and seq>=args.count:
                    break
                time.sleep(1)
        except KeyboardInterrupt:
            pass
        print(f"Sent {seq} packets")
if __name__=="__main__":
    main()
