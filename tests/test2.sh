#!/bin/bash

echo "Test 2: video"
curl -v -H "Connection: close" -x http://localhost:5252 http://commondatastorage.googleapis.com/gtv-videos-bucket/sample/BigBuckBunny.mp4 --output test2.mp4
echo "Test 2 passed"
