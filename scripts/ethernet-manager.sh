#!/bin/sh
ulimit -c unlimited
name="ethernet-manager"

case $1 in
    start|boot)
        source /etc/environment
        ${name} -D
        ;;
    stop|shutdown)
        if [ -f /var/run/${name}.pid ]; then
            kill `cat /var/run/${name}.pid`
        else
            killall ${name}
	fi
        ;;
    debuginfo)
        ubus-cli "Ethernet.?"
        ;;
    restart)
        $0 stop
        $0 start
        ;;
    *)
        echo "Usage : $0 [start|boot|stop|shutdown|debuginfo|restart]"
        ;;
esac

