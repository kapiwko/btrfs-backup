set -l btrfs_backupctl_commands profile repository status installation runner restore target
complete -c btrfs-backupctl -n 'not __fish_seen_subcommand_from $btrfs_backupctl_commands' -a "$btrfs_backupctl_commands"
complete -c btrfs-backupctl -l status-root -r -d 'Override status root'
complete -c btrfs-backupctl -l history-root -r -d 'Override history root'
complete -c btrfs-backupctl -l profile-dir -r -d 'Override profile root'
complete -c btrfs-backupctl -l version -s V -d 'Show version'
complete -c btrfs-backupctl -l profile -r -d 'Select profile'
complete -c btrfs-backupctl -l help -s h -d 'Show help'
complete -c btrfs-backupctl -n '__fish_seen_subcommand_from repository' -a 'rebuild repair'
complete -c btrfs-backupctl -n '__fish_seen_subcommand_from repair' -l recovery-root -r -d 'Private local recovery storage'
complete -c btrfs-backupctl -n '__fish_seen_subcommand_from repair' -l apply -d 'Test repair on metadata image before repairing target'
complete -c btrfs-backupctl -n '__fish_seen_subcommand_from repair' -l prepare-target -d 'Unlock and unmount the target before diagnosis'
