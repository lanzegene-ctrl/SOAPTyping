#!/bin/bash
# ============================================================================
# package_mac.sh — 一键把 SOAPTyping 打包成自包含、可双击的 macOS .app
#
#   1) qmake + make 编译(源码外构建，保持 src/ 干净)
#   2) 拷成 项目根/SoapTyping.app
#   3) macdeployqt 打入 Qt 框架 + 插件(含 sqldrivers/libqsqlite、platforms/libqcocoa)
#   4) 把只读数据拷进 Contents/MacOS/(初始数据库、字体)
#   5) ad-hoc 签名 + 校验
#
# 用法:
#   ./package_mac.sh                # 增量构建并打包
#   ./package_mac.sh --clean        # 先清空构建目录再全新编译
#   QMAKE=/path/to/qmake ./package_mac.sh   # 指定 qmake
# ============================================================================
set -euo pipefail

# --- 定位到项目根目录(脚本所在目录) ---
ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$ROOT"

APP_NAME="SoapTyping"                       # 最终 .app 名字
PRO="$ROOT/src/HLA.pro"
BUILD_DIR="$ROOT/build"
APP_OUT="$ROOT/${APP_NAME}.app"
DEP="$ROOT/dependence"                       # 运行数据来源

# 需要拷进 .app 的只读数据(相对 dependence/)。
# config.dat / keyfile 已移除：代码从未引用(前者是 config.ini 的前身，
# 后者是旧版授权密钥)，且内含明文口令与密钥，不应随包分发。
DATA_ITEMS=(DataBase font)

# --- 定位 qmake / macdeployqt ---
QMAKE="${QMAKE:-}"
if [[ -z "$QMAKE" ]]; then
  for c in /opt/homebrew/opt/qt/bin/qmake /usr/local/opt/qt/bin/qmake "$(command -v qmake 2>/dev/null || true)"; do
    [[ -x "$c" ]] && QMAKE="$c" && break
  done
fi
[[ -x "$QMAKE" ]] || { echo "❌ 找不到 qmake，请用 QMAKE=/path/to/qmake 指定"; exit 1; }
QT_BIN="$(dirname "$QMAKE")"
MACDEPLOYQT="$QT_BIN/macdeployqt"
[[ -x "$MACDEPLOYQT" ]] || { echo "❌ 找不到 macdeployqt: $MACDEPLOYQT"; exit 1; }

echo "▶ qmake:        $QMAKE"
echo "▶ macdeployqt:  $MACDEPLOYQT"
echo "▶ 输出:         $APP_OUT"
echo

# --- 1) 编译(源码外构建) ---
if [[ "${1:-}" == "--clean" ]]; then
  echo "▶ 清空构建目录 $BUILD_DIR"
  rm -rf "$BUILD_DIR"
fi
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"
echo "▶ [1/5] qmake + make..."
"$QMAKE" "$PRO" >/dev/null
make -j"$(sysctl -n hw.ncpu)" >/dev/null
BUILT_APP="$BUILD_DIR/${APP_NAME}.app"
# .pro 的 TARGET 是小写 soaptyping，构建产物是 soaptyping.app
[[ -d "$BUILD_DIR/soaptyping.app" ]] && BUILT_APP="$BUILD_DIR/soaptyping.app"
[[ -d "$BUILT_APP" ]] || { echo "❌ 编译未产出 .app：$BUILT_APP"; exit 1; }
cd "$ROOT"

# --- 2) 拷到项目根 ---
echo "▶ [2/5] 拷出 $APP_OUT"
rm -rf "$APP_OUT"
cp -R "$BUILT_APP" "$APP_OUT"

# --- 3) macdeployqt 打入 Qt ---
echo "▶ [3/5] macdeployqt(打入 Qt 框架与插件)..."
"$MACDEPLOYQT" "$APP_OUT" >/dev/null 2>&1 || { echo "❌ macdeployqt 失败"; exit 1; }
# sqlite 驱动是数据库刚需，校验一下
[[ -f "$APP_OUT/Contents/PlugIns/sqldrivers/libqsqlite.dylib" ]] \
  || echo "⚠️  未发现 sqldrivers/libqsqlite.dylib，数据库可能无法打开！"

# --- 4) 拷只读初始数据 ---
# 包内只放只读资源。可写数据(配置/日志/数据库)由程序放到
# ~/Library/Application Support/SoapTyping：包是签名的，运行时往里写会让签名失效。
# DataBase/ 在此仅作初始种子，首次运行由 Core::SeedAppDataIfNeeded() 拷成工作副本。
echo "▶ [4/5] 拷只读初始数据到 Contents/MacOS/"
MACOS="$APP_OUT/Contents/MacOS"
[[ -d "$DEP" ]] || { echo "❌ 找不到运行数据目录 $DEP"; exit 1; }
for item in "${DATA_ITEMS[@]}"; do
  if [[ -e "$DEP/$item" ]]; then
    cp -R "$DEP/$item" "$MACOS/"
    echo "    + $item"
  else
    echo "⚠️  跳过(不存在): $DEP/$item"
  fi
done
# 种子库不该带上一次运行遗留的 SQLite 边车文件：它们会被当成有效的 WAL 一起拷给用户，
# 且随时可能让签名在打包当下就是脏的。
rm -f "$MACOS/DataBase/SoapTypingDB.db-wal" "$MACOS/DataBase/SoapTypingDB.db-shm"
find "$MACOS" -name '.DS_Store' -delete 2>/dev/null || true
# 不再预置 config.ini、不再创建 log/：二者都已移出包外，留在包内只会误导。

# --- 5) ad-hoc 签名 + 校验 ---
echo "▶ [5/5] ad-hoc 签名..."
codesign --force --deep --sign - "$APP_OUT" >/dev/null 2>&1 || { echo "❌ 签名失败"; exit 1; }
xattr -dr com.apple.quarantine "$APP_OUT" 2>/dev/null || true
codesign --verify --deep "$APP_OUT" 2>/dev/null && echo "    签名校验通过" || echo "⚠️  签名校验未通过"

echo
echo "✅ 完成:$APP_OUT  ($(du -sh "$APP_OUT" | cut -f1))"
echo "   双击即可运行(无终端)。发给他人首次打开需右键→打开。"
