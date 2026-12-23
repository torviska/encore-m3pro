#!/usr/bin/env bash
source /etc/profile
#DUMP_FILE=`date +"%Y-%m-%d-%H-%M-%S"`-dump
#/usr/project/bin/gdb /usr/project/bin/player 0</usr/project/bin/debug_cmd > /data/userfs/$DUMP_FILE
#ulimit -c unlimited
#echo "/mnt/sd_0/m5log/core-%e-%p-%t"> proc/sys/kernel/core_pattern
if [ -f /data/dev_boot_sd ]; then
	i=0
	while [ $i -lt 10 ] && [ ! -f /mnt/sd_0/player_dev ]; do
		sleep 1
		i=$((i + 1))
	done
	if [ -f /mnt/sd_0/player_dev ]; then
		mount --bind /mnt/sd_0/player_dev /usr/project/bin/player
	fi
fi
if [ -f "log_to_file" ];then
	/usr/project/bin/player_daemon >> /data/player_log 2>&1
else
	/usr/project/bin/player_daemon
fi
