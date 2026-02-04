#!/bin/bash

echo "Test 3: video and image"
curl -v -H "Connection: close" -x http://localhost:5252 http://commondatastorage.googleapis.com/gtv-videos-bucket/sample/BigBuckBunny.mp4 --output test3.mp4 &
sleep 1
curl -v -H "Connection: close" -x http://localhost:5252 http://httpbin.org/image/jpeg --output test3.jpg
