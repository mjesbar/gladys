# -----------------------------------------------------------------------------------------------
# Never use this Makefile commands for Github Action Workflows!!!
# THIS IS ONLY MEANT FOR LOCAL DEVELOPMENT
# -----------------------------------------------------------------------------------------------

.PHONY: eval-qwen3_5 eval-qwen2_5 eval-llama3_2 eval-granite3_1 eval-falcon3 build-linux build-macos build-windows package-linux package-macos package-windows clean-linux clean-macos clean-windows db

eval-qwen3_5:
	scripts/evals.sh qwen3_5

eval-qwen2_5:
	scripts/evals.sh qwen2_5

eval-llama3_2:
	scripts/evals.sh llama3_2

eval-granite3_1:
	scripts/evals.sh granite3_1

eval-falcon3:
	scripts/evals.sh falcon3

build-linux:
	QT_ROOT_DIR=~/gladys/qt-6.8.3/gcc_64 scripts/build.sh --os linux --arch x64 --ma-debug off

build-macos:
	sshpass -p "mjesbar" \
	ssh -t mjesbar@localhost -p 2222 'bash -l -c "export QT_ROOT_DIR=~/gladys/qt-6.8.3/macos ; sudo -S mount_9p shared <<< mjesbar && cd /Volumes/shared/gladys && scripts/build.sh --os macos --arch x64 --ma-debug off"'

build-windows:
	sshpass -p "change-me" \
	ssh -t Docker@localhost -p 2222 'powershell -NoProfile -Command "& '\''C:\ProgramData\Microsoft\Windows\Start Menu\Programs\Visual Studio 2026\Visual Studio Tools\VC\x64 Native Tools Command Prompt for VS.lnk'\''; & '\''C:\Program Files\Git\bin\bash.exe'\'' -c '\''cd /c/Users/Docker/Desktop/Shared/gladys && ls -la && export QT_ROOT_DIR=~/gladys/qt-6.8.3/msvc2022_64 && scripts/build.sh --os windows --arch x64 --ma-debug off'\'' "'

package-linux:
	QT_ROOT_DIR=~/gladys/qt-6.8.3/gcc_64 scripts/package.sh --os linux --arch x64 --version 0.0.0

package-macos:
	sshpass -p "mjesbar" \
	ssh -t mjesbar@localhost -p 2222 'bash -l -c "export QT_ROOT_DIR=~/gladys/qt-6.8.3/macos ; sudo -S mount_9p shared <<< mjesbar && cd /Volumes/shared/gladys && scripts/package.sh --os macos --arch x64 --version 0.0.0"'

package-windows:
	sshpass -p "change-me" \
	ssh -t Docker@localhost -p 2222 'powershell -NoProfile -Command "& '\''C:\ProgramData\Microsoft\Windows\Start Menu\Programs\Visual Studio 2026\Visual Studio Tools\VC\x64 Native Tools Command Prompt for VS.lnk'\''; & '\''C:\Program Files\Git\bin\bash.exe'\'' -c '\''cd /c/Users/Docker/Desktop/Shared/gladys && ls -la && export QT_ROOT_DIR=~/gladys/qt-6.8.3/msvc2022_64 && scripts/package.sh --os windows --arch x64 --version 0.0.0'\'' "'

clean-linux:
	rm -r ~/gladys/dist
	rm -r ~/gladys/build
	rm -r ~/gladys/release

clean-macos:
	sshpass -p "mjesbar" \
	ssh -t mjesbar@localhost -p 2222 'bash -l -c "export QT_ROOT_DIR=~/gladys/qt-6.8.3/macos ; sudo -S mount_9p shared <<< mjesbar && cd /Volumes/shared/gladys && rm -r ~/gladys/dist ~/gladys/build ~/gladys/release"'

clean-windows:
	sshpass -p "change-me" \
	ssh -t Docker@localhost -p 2222 'powershell -NoProfile -Command "Remove-Item -Recurse -Force C:\Users\Docker\gladys\build -ErrorAction SilentlyContinue; Remove-Item -Recurse -Force C:\Users\Docker\gladys\dist -ErrorAction SilentlyContinue; Remove-Item -Recurse -Force C:\Users\Docker\gladys\release -ErrorAction SilentlyContinue"'

db-up:
	scripts/db.sh

db-down:
	docker container rm -f gladys-db
