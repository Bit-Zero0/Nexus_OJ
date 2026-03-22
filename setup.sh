CGROUP_PATH="/sys/fs/cgroup/user.slice/user-1000.slice/oj"
USER="fmy"

# Create top-level cgroup
mkdir -p $CGROUP_PATH

# Delegate ownership
chown -R $USER:$USER $CGROUP_PATH

# Set permissions for key files
chown $USER:$USER $CGROUP_PATH/cgroup.procs
chown $USER:$USER $CGROUP_PATH/cgroup.subtree_control

# Enable controllers
echo "+cpu +memory +pids" > $CGROUP_PATH/cgroup.subtree_control

echo "Setup complete. Top-level cgroup '$CGROUP_PATH' delegated to user '$USER'."