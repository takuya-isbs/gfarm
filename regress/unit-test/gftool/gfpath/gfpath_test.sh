#!/bin/sh
#
# options of gfpath. see lib/libgfarm/gfarm/path_dir_test.c for the
# functions which are called by the options.

. "$srcdir/unit_test.sh"

gfpath=$top_builddir/gftool/gfpath/gfpath

while read option path expected; do
	ut_check "gfpath $option $path" "$expected" "`$gfpath $option $path`"
done <<'EOF'
-b gfarm:/a/b b
-d gfarm:/a/b gfarm:/a
-d gfarm:/a gfarm:/
-D gfarm:/a gfarm:
-D /a/b /a
EOF

ut_check "without a path" 2 "`$gfpath -b 2> /dev/null; echo $?`"
ut_check "without an option" 2 "`$gfpath /a 2> /dev/null; echo $?`"

ut_result
