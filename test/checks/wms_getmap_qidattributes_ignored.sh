#!/bin/bash
# WMS ignores qidattributes whatever its value: the request (with an invalid value) must succeed
# and carry no data-qid attributes.
if [[ ! -s "$1" ]]; then
    echo "empty response"
    exit 1
fi
if grep -q 'data-qid' "$1"; then
    echo "unexpected data-qid attribute"
    exit 1
fi
exit 0
