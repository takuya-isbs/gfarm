#!/bin/sh

. "$srcdir/unit_test.sh"

type flake8 > /dev/null 2>&1 || ut_skip "no flake8"

# do not depend on the configuration of the user
ut_check "flake8 gfptar" "" \
	"`flake8 --isolated $top_srcdir/gftool/gfptar/gfptar 2>&1`"

ut_result
