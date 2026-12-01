#!/bin/bash
# WMS GetMap with qidattributes=1 marks its output like Dali does (the editor's click-to-select).
# The data-qid attributes do not change the rendering, so the image comparison cannot see them.
# Verify that the view and each drawn layer are marked.
status=0
for want in 'data-qid="v1-"' 'data-qid="sea"' 'data-qid="borders"' 'data-qid="europe"' 'data-qid="finland"'; do
    if ! grep -qF "$want" "$1"; then
        echo "missing $want"
        status=1
    fi
done
n=$(grep -o 'data-qid=' "$1" | wc -l)
if [[ $n -ne 5 ]]; then
    echo "expected 5 data-qid attributes, got $n"
    status=1
fi
exit $status
