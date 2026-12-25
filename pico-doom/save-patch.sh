#!/bin/sh
# Saves the changes made in doom/ to doom-changes.patch, which is what git keeps. Run it before committing.
cd "$(dirname "$0")/doom" || exit 1
cp .git/index .git/index.tmp && export GIT_INDEX_FILE=.git/index.tmp
git add -A && git diff --cached --binary HEAD > ../doom-changes.patch; r=$?
rm -f .git/index.tmp; exit $r
