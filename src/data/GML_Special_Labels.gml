graph [
  directed 1

  node [ id 1 label "John Doe" ]
  node [ id 2 label "Smith &amp; Sons" ]
  node [ id 3 label "The &quot;Big&quot; One" ]
  node [ id 4 label "a &lt;b&gt; c" ]
  node [ id 5 label "caf&#233;" ]
  node [ id 6 label "plain" ]

  edge [ source 1 target 2 value 2 ]
  edge [ source 2 target 3 value 1.5 label "first tie" ]
  edge [ source 3 target 4 value -1 ]
  edge [ source 4 target 5 value 1 ]
  edge [ source 5 target 6 value 1 ]
  edge [ source 6 target 1 value 3 ]
]
