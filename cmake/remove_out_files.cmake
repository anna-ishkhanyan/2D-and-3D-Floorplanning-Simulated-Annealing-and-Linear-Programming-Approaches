# Helper script called by the clean-outputs target.
# Removes all .out and .png files from DIR1 and DIR2.
foreach(DIR IN ITEMS "${DIR1}" "${DIR2}")
    file(GLOB OUT_FILES  "${DIR}/*.out")
    file(GLOB PNG_FILES  "${DIR}/*.png")
    foreach(F IN LISTS OUT_FILES PNG_FILES)
        file(REMOVE "${F}")
    endforeach()
endforeach()
