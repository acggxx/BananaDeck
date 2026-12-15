#!/bin/sh
# QA on the real device: launch via BananaOS Ports path, inject key events via uinput, capture frames.
# Usage: scp tools/qa/vpad.py root@<device>:/tmp/vpad.py; scp tools/qa/device_qa.sh root@<device>:/tmp/bd_qa.sh;
#        ssh root@<device> "sh /tmp/bd_qa.sh"     (temporarily patches the Ports entry; re-run install.sh afterwards)
cat > /tmp/qa-patch.sh <<'EOF'
#!/bin/sh
exec sh /data/BananaDeck/launch.sh --dump /tmp/bdqa --dump-every 1 "$@"
EOF
cp /tmp/qa-patch.sh /data/roms/ports/BananaDeck.sh
chmod +x /data/roms/ports/BananaDeck.sh

pkill -x bananadeck 2>/dev/null
sleep 1.5
pkill -9 -x bananadeck 2>/dev/null
sleep 1.5
rm -f /tmp/vpad.cmd /tmp/vpad.ready
mkfifo /tmp/vpad.cmd
python3 /tmp/vpad.py /tmp/vpad.cmd > /tmp/vpad.log 2>&1 &
VPAD=$!
i=0
while [ ! -f /tmp/vpad.ready ] && [ $i -lt 30 ]; do i=$((i+1)); sleep 0.2; done
echo "vpad: $(cat /tmp/vpad.log)"

rm -f /tmp/bdqa/* /tmp/page1_top.bmp /tmp/page1_bottom.bmp /tmp/cleared_top.bmp /tmp/cleared_bottom.bmp
: > /data/BananaDeck/bananadeck.log
printf '%s\n' /data/roms/ports/BananaDeck.sh > /run/banana/launch
sleep 6

echo "key 305" > /tmp/vpad.cmd   # A: page -> 1
sleep 3.5
cp /tmp/bdqa/bottom.bmp /tmp/page1_bottom.bmp 2>/dev/null
cp /tmp/bdqa/top.bmp /tmp/page1_top.bmp 2>/dev/null

echo "key 304" > /tmp/vpad.cmd   # B: back to overview
sleep 3
echo "key 308" > /tmp/vpad.cmd   # Y: clear notifications
sleep 3
cp /tmp/bdqa/top.bmp /tmp/cleared_top.bmp 2>/dev/null
cp /tmp/bdqa/bottom.bmp /tmp/cleared_bottom.bmp 2>/dev/null
echo "key 307" > /tmp/vpad.cmd   # X: rediscover
sleep 3
echo "key 304" > /tmp/vpad.cmd   # B: exit
sleep 4

echo "=== app log"
cat /data/BananaDeck/bananadeck.log
echo "=== vpad log"
cat /tmp/vpad.log
echo "=== ps"
ps -eo pid,comm,args | grep -E 'bananadeck|run-port' | grep -v grep
echo "=== dumps"
ls -la /tmp/page1_bottom.bmp /tmp/cleared_top.bmp 2>&1
kill $VPAD 2>/dev/null
