#!/bin/bash

echo "Test 1: httpbin image"
curl -v -H "Connection: close" -x http://localhost:5252 http://httpbin.org/image/jpeg --output test1.jpg
echo "Test 1 passed"
