#!/bin/sh
#
# gfjournal reads normal and broken journal files.
# see README.txt in $datadir for the contents of the files.
#
# NOTE: do not add a test of a file which is smaller than 4096 bytes,
# because journal_file_open() removes such a file.

. "$srcdir/unit_test.sh"

gfjournal=$top_builddir/gftool/gfjournal/gfjournal
datadir=$top_srcdir/regress/gftool/gfjournal

# usage: check_output EXPECTED_FILE [OPTION] JOURNAL_FILE
check_output()
{
	expected=$1
	shift
	name="gfjournal `basename $expected .out`"
	$gfjournal "$@" > /dev/null 2>&1
	ut_check "$name: exit status" 0 $?
	# only the amount of spaces may be different
	diff=`$gfjournal "$@" 2>&1 | diff -b "$expected" - 2>&1`
	ut_check "$name: output" "" "$diff"
}

for test in \
	no_record \
	one_transaction \
	two_transactions1 two_transactions2 two_transactions3 \
	gap_end gap_middle gap_middle_end \
	bad_record_crc1 bad_record_crc2 \
	bad_record_magic1 bad_record_magic2 \
	lack_record_crc lack_record_data lack_record_datalen
do
	check_output $datadir/$test.out $datadir/$test.gmj
	check_output $datadir/$test-m.out -m $datadir/$test.gmj
done

output=`$gfjournal -l $datadir/one_transaction.gmj |
	awk '$1 ~ /^[0-9]+$/ && NF >= 3 && !/\// {
		print $1, $2, (NF > 3 ? $4 : "-") }'`
ut_check "gfjournal -l" "2 BEGIN -
3 MDHOST_ADD name=mds1.example.com
4 END -" "$output"

ut_check "gfjournal -r" "" "`$gfjournal -r $datadir/one_transaction.gmj`"

# errors
$gfjournal /nonexistent > /dev/null 2>&1
ut_check "nonexistent file: exit status" 1 $?
$gfjournal $datadir/README.txt > /dev/null 2>&1
ut_check "not a journal file: exit status" 1 $?
$gfjournal > /dev/null 2>&1
ut_check "without a file: exit status" 1 $?

ut_result
