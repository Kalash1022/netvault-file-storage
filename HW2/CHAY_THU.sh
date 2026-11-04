#!/bin/sh

echo "========================================"
echo " LE QUANG LOI - 20235767 - IT4062 HW2"
echo "========================================"

run_test() {
    echo
    echo "$ ./resolver $1"
    ./resolver "$1"
}

run_test google.com
run_test 8.8.8.8
run_test lequangloi-20235767.invalid
run_test 259.20.23.57
run_test 1.2.3
