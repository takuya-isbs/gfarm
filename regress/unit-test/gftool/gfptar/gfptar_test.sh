#!/bin/sh
#
# the unit tests of gfptar are embedded in itself

. "$srcdir/unit_test.sh"

$PYTHON -c 'import docopt, schema' 2> /dev/null ||
	ut_skip "no $PYTHON, docopt or schema"

exec $PYTHON $top_srcdir/gftool/gfptar/gfptar --test-unit
