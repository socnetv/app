Creator "hand-written, in the layout of graph editors"
Version "2.0"
graph
[
  directed 1
  node
  [
    id 1
    label "Ada Lovelace"
    graphics
    [
      x 10.0
      y 20.0
      w 30.0
      h 30.0
      type "rectangle"
      fill "#FFCC00"
      outline "#000000"
    ]
    LabelGraphics
    [
      text "Ada"
      fontSize 12
    ]
    group "analysts"
  ]
  node
  [
    id 2
    label "Charles Babbage"
    graphics
    [
      x 210.0
      y 20.0
      type "ellipse"
      fill "#99CCFF"
    ]
    group "engineers"
  ]
  node
  [
    id 3
    label "Mary Somerville"
    graphics
    [
      center [ x 110.0 y 160.0 ]
      type "diamond"
    ]
    group "analysts"
  ]
  edge
  [
    source 1
    target 2
    info [ kind "letters" years [ from 1833 to 1843 ] ]
    value 3
    label "wrote to"
    graphics
    [
      fill "#00AA00"
    ]
    kind "strong"
  ]
  edge
  [
    source 2
    target 3
    value 1.5
  ]
  edge
  [
    source 3
    target 1
  ]
]
