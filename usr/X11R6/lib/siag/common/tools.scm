;; Common stuff for the Tools menu

(if (stat (string-append SIAGHOME "/pw/pw.scm"))
  (add-menu-entry "Tools" "Pathetic Writer" "(spawn \"pw\")"))
(if (stat (string-append SIAGHOME "/siag/siag.scm"))
  (add-menu-entry "Tools" "Scheme In A Grid" "(spawn \"siag\")"))
(if (stat (string-append SIAGHOME "/egon/egon.scm"))
  (add-menu-entry "Tools" "Egon Animator" "(spawn \"egon\")"))
(add-menu-entry "Tools" "Terminal" "(spawn \"xterm -sb -sl 500 -j -ls -fn 7x14\")")

