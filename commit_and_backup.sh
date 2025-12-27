#!/bin/bash
set -e

echo "=== Step 1: Cleaning build directories ==="
cd /home/nav/Apriltag/StandAlone
find . -type d -name "build" -exec rm -rf {} + 2>/dev/null || true
find . -type d -name ".build" -exec rm -rf {} + 2>/dev/null || true
echo "Build directories cleaned"

echo ""
echo "=== Step 2: Committing and pushing Tools submodule ==="
cd /home/nav/Apriltag/StandAlone/Tools
git add apriltag_debug_gui.cu apriltag_debug_gui.cpp
git commit -m "Fix camera device number extraction and resolution detection for Arducam cameras" || echo "No changes to commit in Tools"
git push origin main || echo "Push failed or already up to date"

echo ""
echo "=== Step 3: Committing and pushing main repository ==="
cd /home/nav/Apriltag/StandAlone
git add Tools
git commit -m "Update Tools submodule: Fix Arducam camera device extraction" || echo "No changes to commit in main repo"
git push origin main || echo "Push failed or already up to date"

echo ""
echo "=== Step 4: Creating backup ==="
# Try /home/backup first, if that fails, use ~/backup
BACKUP_DIR=""
if mkdir -p /home/backup 2>/dev/null && [ -w /home/backup ]; then
    BACKUP_DIR="/home/backup"
elif mkdir -p ~/backup 2>/dev/null; then
    BACKUP_DIR=~/backup
    echo "Note: Using ~/backup instead of /home/backup (permission denied)"
else
    echo "Error: Cannot create backup directory. Trying with sudo..."
    sudo mkdir -p /home/backup
    sudo chown $USER:$USER /home/backup
    BACKUP_DIR="/home/backup"
fi

if [ -n "$BACKUP_DIR" ]; then
    rsync -av --exclude='.git' --exclude='build' --exclude='.build' /home/nav/Apriltag/StandAlone/ "$BACKUP_DIR/StandAlone/"
    echo "Backup completed at $BACKUP_DIR/StandAlone"
    du -sh "$BACKUP_DIR/StandAlone"
else
    echo "Error: Could not create backup directory"
fi

echo ""
echo "=== All steps completed! ==="

