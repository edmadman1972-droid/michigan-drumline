-- Michigan Drumline Player: plays Michigan Drumline's fills and cadences as MIDI notes.
-- Snap it onto Michigan Drumline, then use Reason's "Send to Track" to print the notes.

format_version = "1.0"

long_name   = "Michigan Drumline Player"   -- max 40 characters
medium_name = "MichDrum Player"            -- max 20
short_name  = "MD Player"                  -- max 10

product_id     = "com.yourname.MichiganDrumlinePlayer"
manufacturer   = "Your Name"
version_number = "1.0.0d1"

device_type = "note_player"
device_categories = { "Drums" }   -- check the SDK's category list for Players before submitting

supports_patches = false
device_height_ru = 3

automation_highlight_color = { r = 60, g = 255, b = 2 }

accepts_notes = true
supports_performance_automation = false
