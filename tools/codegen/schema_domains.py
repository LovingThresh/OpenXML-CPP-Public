def domain(path):
    parts = set(path.lower().replace("::", "/").split("/"))
    if parts & {"wordprocessing", "word", "math", "coverpageprops"}:
        return "word"
    if parts & {"spreadsheet", "spreadsheetml", "excel", "excelac", "richvaluerel", "featurepropertybag", "slicer", "timeslicer"}:
        return "sheet"
    if parts & {"presentation", "powerpoint"}:
        return "deck"
    return "shared"
