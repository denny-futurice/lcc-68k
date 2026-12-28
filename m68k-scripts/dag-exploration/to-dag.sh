#!/bin/bash
printf "source code:\n\n"
cat $1

printf "rcc output:\n\n"
../../build/rcc -target=symbolic $1
