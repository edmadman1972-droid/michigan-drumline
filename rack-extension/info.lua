-- Michigan Drumline: HBCU drumline Rack Extension.
-- Before a public build, product_id / manufacturer / version_number must match what you
-- register with Reason Studios. These values are fine for local testing in Recon.

format_version = "1.0"

long_name   = "Michigan Drumline HBCU Percussion" -- max 40 characters
medium_name = "Michigan Drumline"       -- max 20
short_name  = "MichDrum"                -- max 10

product_id     = "com.yourname.MichiganDrumline"
manufacturer   = "Your Name"
version_number = "1.0.0d1"

device_type = "instrument"
device_categories = { "Drums" }

supports_patches = true
default_patch = "/Public/Init.repatch"
device_height_ru = 6

automation_highlight_color = { r = 60, g = 255, b = 2 }

accepts_notes = true
auto_create_track = true
auto_create_note_lane = true
supports_performance_automation = false
