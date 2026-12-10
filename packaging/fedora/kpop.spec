%global debug_package %{nil}

Name:           kpop
Version:        %{?pkg_version}%{!?pkg_version:0.1.3}
Release:        1%{?dist}
Summary:        KDE Plasma 6 Wayland floating selection toolbar with libei paste-back

License:        GPL-3.0-or-later
URL:            https://github.com/jacostag/kpop

Requires:       qt6-qtbase
Requires:       qt6-qtdeclarative
Requires:       layer-shell-qt
Requires:       kf6-kguiaddons
Requires:       kf6-kglobalaccel
Requires:       kf6-knotifications
Requires:       kf6-kconfig
Requires:       kf6-kcoreaddons
Requires:       kf6-kstatusnotifieritem
Requires:       kf6-kirigami
Requires:       kf6-qqc2-desktop-style
Requires:       libei
Requires:       wl-clipboard

%description
Native C++20 / Qt 6 / KF6 / LayerShellQt floating selection toolbar for
KDE Plasma 6 on Wayland, with persistent libei RemoteDesktop key injection,
system tray icon, and Breeze Settings window.

%install
cp -a %{staged_root}/* %{buildroot}/

%files
/usr/bin/kpop
/usr/share/applications/org.kde.kpop.desktop
/usr/share/icons/hicolor/scalable/apps/org.kde.kpop.svg
/usr/share/kpop/
/usr/share/kwin/scripts/kwin-kpop-cursor-bridge/
/usr/lib/systemd/user/kpop.service
