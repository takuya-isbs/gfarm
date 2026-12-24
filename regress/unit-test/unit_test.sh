# assertion helpers for the tests of commands. include this by "."
#
# a test is invoked with the following environment variables:
#	top_builddir, top_srcdir, srcdir, PYTHON

LC_ALL=C
export LC_ALL

ut_checks=0
ut_failures=0

# usage: ut_check DESCRIPTION EXPECTED RESULT
ut_check()
{
	ut_checks=`expr $ut_checks + 1`
	if [ x"$2" != x"$3" ]; then
		ut_failures=`expr $ut_failures + 1`
		echo "$0: failed: $1: '$2' is expected, but '$3'"
	fi
}

ut_skip()
{
	echo "$1"
	exit 77
}

ut_result()
{
	echo "$ut_checks checks, $ut_failures failures"
	[ $ut_checks -gt 0 ] && [ $ut_failures -eq 0 ]
	exit
}
