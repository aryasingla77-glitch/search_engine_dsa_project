@echo off
echo ============================================
echo   Building NeuralSearch Engine...
echo ============================================
echo.

g++ -std=c++14 -Wall -O2 -Iinclude -o search_engine.exe src/main.cpp src/indexer.cpp src/ranker.cpp src/searcher.cpp src/server.cpp -lws2_32

if %errorlevel% neq 0 (
    echo.
    echo  [FAILED] Build failed! Check the errors above.
    exit /b 1
)

echo.
echo  [SUCCESS] Build complete!
echo  Run with:  search_engine.exe
echo.
