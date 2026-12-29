R"mcp(
{
  "name": "job_status",
  "title": "Job Status",
  "description": "State and result of an order of the interface (action, menu, dialog, flex, import and export tools), by the job number of its answer.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "job": {
        "type": "integer",
        "minimum": 1
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55
      }
    },
    "additionalProperties": false,
    "required": [
      "job"
    ]
  }
},
{
  "name": "action_list",
  "title": "List Actions",
  "description": "Every registered action, with its path, label and whether it is enabled. The filter is looked for in both.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "filter": {
        "type": "string"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false
  }
},
{
  "name": "action_run",
  "title": "Run Action",
  "description": "Run an action by its path. If it opens a dialog, the answer has waitingFor with its title: go on with dialog_get.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "path": {
        "type": "string",
        "description": "Group/name, for example Editor/logic-new-instrument"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "path"
    ]
  }
},
{
  "name": "menu_list",
  "title": "List Menus",
  "description": "Without menu, the names of the menus of the bar; with it, all its orders and submenus as they are now.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "menu": {
        "type": "string"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false
  }
},
{
  "name": "menu_run",
  "title": "Run Menu Order",
  "description": "Run an order of the menu bar.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "path": {
        "type": "array",
        "items": {
          "type": "string"
        },
        "description": "For example [\"File\", \"Export\", \"All Tracks as Audio Files…\"]"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "path"
    ]
  }
},
{
  "name": "dialog_get",
  "title": "Open Dialogs",
  "description": "The dialogs of OpenLogic that are open, the newest first: title, buttons and fields. Those that draw their own content only show their buttons.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false
  }
},
{
  "name": "dialog_set",
  "title": "Set Dialog Field",
  "description": "Change a field of the newest dialog, or of the one with that title. A choice takes one of its options; a check, true or false.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "title": {
        "type": "string"
      },
      "label": {
        "type": "string"
      },
      "value": {
        "type": "string"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "label",
      "value"
    ]
  }
},
{
  "name": "dialog_press",
  "title": "Press Dialog Button",
  "description": "Press a button of the newest dialog, or of the one with that title.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "title": {
        "type": "string"
      },
      "button": {
        "type": "string"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "button"
    ]
  }
},
{
  "name": "files_next",
  "title": "Files for the Next File Window",
  "description": "The next file window that would open within 60 seconds does not: it takes these files. An empty list forgets them.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "paths": {
        "type": "array",
        "items": {
          "type": "string"
        },
        "description": "Absolute paths"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "paths"
    ]
  }
},
{
  "name": "region_select",
  "title": "Select Regions",
  "description": "Select these regions in the Tracks area, and no others.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "regionIds": {
        "type": "array",
        "items": {
          "type": "string"
        }
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "regionIds"
    ]
  }
},
{
  "name": "flex_get",
  "title": "Get Flex",
  "description": "Flex of a track or of a region: mode, options, flex markers, transients and notes. Positions are samples of the source: on the timeline, minus startSample plus positionSample. A region has transients and notes once it says analysed.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "trackId": {
        "type": "string",
        "description": "As in tracks_list"
      },
      "regionId": {
        "type": "string",
        "description": "As in track_get_regions"
      },
      "details": {
        "type": "boolean",
        "description": "Markers, transients and notes. Default: only for one region"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false
  }
},
{
  "name": "flex_set_track",
  "title": "Set Flex Mode",
  "description": "Turn Flex on or off in an audio track and choose its mode: pitch is Flex Pitch; the others, Flex Time.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "trackId": {
        "type": "string",
        "description": "As in tracks_list"
      },
      "on": {
        "type": "boolean",
        "description": "Default true"
      },
      "mode": {
        "type": "string",
        "enum": [
          "automatic",
          "pitch",
          "monophonic",
          "slicing",
          "rhythmic",
          "polyphonic",
          "speed",
          "tempophone"
        ]
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "trackId"
    ]
  }
},
{
  "name": "flex_set_options",
  "title": "Set Flex Options",
  "description": "Change the Flex options of all the regions of a track. Each one is only heard in the modes that use it.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "trackId": {
        "type": "string",
        "description": "As in tracks_list"
      },
      "fillGaps": {
        "type": "boolean"
      },
      "decayMs": {
        "type": "number",
        "minimum": 0,
        "maximum": 5000,
        "description": "0: it does not fade"
      },
      "sliceLength": {
        "type": "number",
        "minimum": 1,
        "maximum": 100
      },
      "percussive": {
        "type": "boolean"
      },
      "loopLength": {
        "type": "number",
        "minimum": 1,
        "maximum": 100
      },
      "loopOffsetMs": {
        "type": "number",
        "minimum": 0,
        "maximum": 100
      },
      "complex": {
        "type": "boolean"
      },
      "grainSizeMs": {
        "type": "number",
        "minimum": 5,
        "maximum": 500
      },
      "crossfade": {
        "type": "number",
        "minimum": 0,
        "maximum": 100
      },
      "formantTrack": {
        "type": "number",
        "minimum": 0,
        "maximum": 100
      },
      "formantShift": {
        "type": "number",
        "minimum": -1200,
        "maximum": 1200
      },
      "keepUnvoicedFormants": {
        "type": "boolean"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "trackId"
    ]
  }
},
{
  "name": "flex_set_markers",
  "title": "Set Flex Markers",
  "description": "Replace all the flex markers of a region, in Flex Time. from is the place in the source and to where it is heard, both in samples of the source.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "regionId": {
        "type": "string",
        "description": "As in track_get_regions"
      },
      "markers": {
        "type": "array",
        "items": {
          "type": "object",
          "properties": {
            "from": {
              "type": "integer"
            },
            "to": {
              "type": "integer"
            }
          },
          "required": [
            "from"
          ],
          "additionalProperties": false
        }
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "regionId",
      "markers"
    ]
  }
},
{
  "name": "flex_set_notes",
  "title": "Edit Flex Pitch Notes",
  "description": "Change notes of a region, in Flex Pitch. What is not said stays as it is.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "regionId": {
        "type": "string",
        "description": "As in track_get_regions"
      },
      "notes": {
        "type": "array",
        "items": {
          "type": "object",
          "properties": {
            "index": {
              "type": "integer",
              "minimum": 0
            },
            "key": {
              "type": "integer",
              "minimum": 0,
              "maximum": 127,
              "description": "MIDI note"
            },
            "correction": {
              "type": "number",
              "minimum": 0,
              "maximum": 100,
              "description": "Percent; it also sets fine"
            },
            "fine": {
              "type": "number",
              "minimum": -50,
              "maximum": 50,
              "description": "Cents"
            },
            "driftIn": {
              "type": "number",
              "minimum": -2400,
              "maximum": 2400
            },
            "driftOut": {
              "type": "number",
              "minimum": -2400,
              "maximum": 2400
            },
            "vibrato": {
              "type": "number",
              "minimum": -400,
              "maximum": 600,
              "description": "Percent"
            },
            "gain": {
              "type": "number",
              "minimum": -30,
              "maximum": 30,
              "description": "dB"
            },
            "formant": {
              "type": "number",
              "minimum": -1200,
              "maximum": 1200,
              "description": "Cents"
            }
          },
          "required": [
            "index"
          ],
          "additionalProperties": false
        }
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "regionId",
      "notes"
    ]
  }
},
{
  "name": "flex_quantize",
  "title": "Flex Time Quantize Notes",
  "description": "Move notes of Flex Pitch to the grid. A grid of 0 puts them where they were sung.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "regionId": {
        "type": "string",
        "description": "As in track_get_regions"
      },
      "notes": {
        "type": "array",
        "items": {
          "type": "integer",
          "minimum": 0
        },
        "description": "Their indexes. Default: all that are heard"
      },
      "grid": {
        "type": "number",
        "minimum": 0,
        "maximum": 4,
        "description": "In quarter notes. Default 0.25, a 1/16"
      },
      "strength": {
        "type": "number",
        "minimum": 0,
        "maximum": 100,
        "description": "Percent. Default 100"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "regionId"
    ]
  }
},
{
  "name": "flex_scale_quantize",
  "title": "Flex Scale Quantize",
  "description": "Put notes of Flex Pitch on the nearest key of a scale, from how they were sung.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "regionId": {
        "type": "string",
        "description": "As in track_get_regions"
      },
      "notes": {
        "type": "array",
        "items": {
          "type": "integer",
          "minimum": 0
        },
        "description": "Their indexes. Default: all that are heard"
      },
      "root": {
        "type": "integer",
        "minimum": -1,
        "maximum": 11,
        "description": "0 is C. Default -1: every key is good"
      },
      "scale": {
        "type": "string",
        "enum": [
          "Major",
          "Natural Minor",
          "Harmonic Minor",
          "Melodic Minor",
          "Major Pentatonic",
          "Minor Pentatonic",
          "Major Blues",
          "Minor Blues",
          "Dorian",
          "Phrygian",
          "Lydian",
          "Mixolydian",
          "Locrian"
        ]
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "regionId"
    ]
  }
},
{
  "name": "flex_reset",
  "title": "Reset Flex Edits",
  "description": "Remove the edits of the current mode, or all of them, of a region or of a whole track.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "trackId": {
        "type": "string",
        "description": "As in tracks_list"
      },
      "regionId": {
        "type": "string",
        "description": "As in track_get_regions"
      },
      "everything": {
        "type": "boolean"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false
  }
},
{
  "name": "import_files",
  "title": "Import Audio and MIDI Files",
  "description": "Import files, each on a new track, or one after another in trackId. Without a position, at the playhead.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "paths": {
        "type": "array",
        "items": {
          "type": "string"
        },
        "description": "Absolute paths"
      },
      "trackId": {
        "type": "string",
        "description": "As in tracks_list"
      },
      "sample": {
        "type": "integer",
        "minimum": 0
      },
      "bar": {
        "type": "integer",
        "minimum": 1
      },
      "beat": {
        "type": "number",
        "minimum": 1
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "paths"
    ]
  }
},
{
  "name": "import_project",
  "title": "Import MusicXML, Final Cut Pro XML, AAF or a Logic project",
  "description": "Import a score or an edit in the open project. An AAF is opened as a new project, and this one is closed.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "kind": {
        "type": "string",
        "enum": [
          "musicxml",
          "finalcut",
          "aaf",
          "logic"
        ]
      },
      "path": {
        "type": "string"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "kind",
      "path"
    ]
  }
},
{
  "name": "export_project",
  "title": "Bounce Project",
  "description": "Bounce the project or a section to a file, without its dialog. By default, from the start to the end of the last region.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "path": {
        "type": "string",
        "description": "Absolute. The extension is that of the format"
      },
      "format": {
        "type": "string",
        "enum": [
          "wave",
          "aiff",
          "mp3",
          "flac"
        ]
      },
      "bitDepth": {
        "type": "string",
        "enum": [
          "24",
          "16",
          "32float"
        ]
      },
      "sampleRate": {
        "type": "string",
        "enum": [
          "44100",
          "48000",
          "88200",
          "96000",
          "192000"
        ],
        "description": "Default: that of the project"
      },
      "normalize": {
        "type": "string",
        "enum": [
          "overload",
          "on",
          "off"
        ],
        "description": "Default overload: Overload Protection Only"
      },
      "dither": {
        "type": "string",
        "enum": [
          "none",
          "triangular",
          "noise shaping"
        ]
      },
      "replace": {
        "type": "boolean",
        "description": "Overwrite what exists. Default false"
      },
      "startSample": {
        "type": "integer",
        "minimum": 0
      },
      "endSample": {
        "type": "integer",
        "minimum": 0
      },
      "startBar": {
        "type": "integer",
        "minimum": 1
      },
      "startBeat": {
        "type": "number",
        "minimum": 1
      },
      "endBar": {
        "type": "integer",
        "minimum": 1
      },
      "endBeat": {
        "type": "number",
        "minimum": 1
      },
      "realtime": {
        "type": "boolean"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "path"
    ]
  }
},
{
  "name": "movie",
  "title": "Movie of the Project",
  "description": "Open a movie, or write a copy of the one that is open with the sound of the project (MP4).",
  "inputSchema": {
    "type": "object",
    "properties": {
      "open": {
        "type": "string",
        "description": "Absolute path of a movie"
      },
      "export": {
        "type": "string",
        "description": "Absolute path of the new .mp4"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false
  }
},
{
  "name": "export_logic",
  "title": "Export as Logic Project",
  "description": "Write the open project as a new project of Logic Pro. It says what could not be written.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "path": {
        "type": "string",
        "description": "Absolute path of the new .logicx"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "path"
    ]
  }
},
{
  "name": "export_tracks",
  "title": "Export Tracks",
  "description": "Export each track to an audio file in a folder. By default, all that are not muted.",
  "inputSchema": {
    "type": "object",
    "properties": {
      "path": {
        "type": "string",
        "description": "Absolute path of the folder"
      },
      "format": {
        "type": "string",
        "enum": [
          "wave",
          "aiff",
          "mp3",
          "flac"
        ]
      },
      "bitDepth": {
        "type": "string",
        "enum": [
          "24",
          "16",
          "32float"
        ]
      },
      "sampleRate": {
        "type": "string",
        "enum": [
          "44100",
          "48000",
          "88200",
          "96000",
          "192000"
        ],
        "description": "Default: that of the project"
      },
      "normalize": {
        "type": "string",
        "enum": [
          "overload",
          "on",
          "off"
        ],
        "description": "Default overload: Overload Protection Only"
      },
      "dither": {
        "type": "string",
        "enum": [
          "none",
          "triangular",
          "noise shaping"
        ]
      },
      "replace": {
        "type": "boolean",
        "description": "Overwrite what exists. Default false"
      },
      "startSample": {
        "type": "integer",
        "minimum": 0
      },
      "endSample": {
        "type": "integer",
        "minimum": 0
      },
      "startBar": {
        "type": "integer",
        "minimum": 1
      },
      "startBeat": {
        "type": "number",
        "minimum": 1
      },
      "endBar": {
        "type": "integer",
        "minimum": 1
      },
      "endBeat": {
        "type": "number",
        "minimum": 1
      },
      "trackIds": {
        "type": "array",
        "items": {
          "type": "string"
        }
      },
      "bypassEffects": {
        "type": "boolean"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "path"
    ]
  }
},
{
  "name": "export_region",
  "title": "Export Region",
  "description": "Export a region: an audio one with the format that is asked for, a MIDI one as a MIDI file (.mid).",
  "inputSchema": {
    "type": "object",
    "properties": {
      "regionId": {
        "type": "string",
        "description": "As in track_get_regions"
      },
      "path": {
        "type": "string",
        "description": "Absolute. The extension is that of the format"
      },
      "format": {
        "type": "string",
        "enum": [
          "wave",
          "aiff",
          "mp3",
          "flac"
        ]
      },
      "bitDepth": {
        "type": "string",
        "enum": [
          "24",
          "16",
          "32float"
        ]
      },
      "sampleRate": {
        "type": "string",
        "enum": [
          "44100",
          "48000",
          "88200",
          "96000",
          "192000"
        ],
        "description": "Default: that of the project"
      },
      "normalize": {
        "type": "string",
        "enum": [
          "overload",
          "on",
          "off"
        ],
        "description": "Default overload: Overload Protection Only"
      },
      "dither": {
        "type": "string",
        "enum": [
          "none",
          "triangular",
          "noise shaping"
        ]
      },
      "replace": {
        "type": "boolean",
        "description": "Overwrite what exists. Default false"
      },
      "waitSeconds": {
        "type": "number",
        "minimum": 0,
        "maximum": 55,
        "description": "How long to wait for the answer. Default 10. If it has not finished, ask job_status with the job number."
      }
    },
    "additionalProperties": false,
    "required": [
      "regionId",
      "path"
    ]
  }
}
)mcp"
