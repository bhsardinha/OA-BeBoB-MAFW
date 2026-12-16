# dmgbuild settings: OpenAudio Riddle -- the app and an Applications shortcut (drag to install).
import os.path
app = defines["app"]
format = "UDZO"
filesystem = "HFS+"
size = None
files = [(app, "OpenAudio Riddle.app")]
icon = os.path.join(app, "Contents", "Resources", "Riddle.icns")   # volume icon = the app icon
symlinks = {"Applications": "/Applications"}
icon_locations = {"OpenAudio Riddle.app": (150, 170), "Applications": (410, 170)}
window_rect = ((200, 140), (560, 360))
default_view = "icon-view"
show_status_bar = False
show_tab_view = False
show_toolbar = False
show_pathbar = False
show_sidebar = False
arrange_by = None
label_pos = "bottom"
text_size = 13
icon_size = 112
