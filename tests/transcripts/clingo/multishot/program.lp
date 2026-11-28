#script (python)
def main(control):
    control.ground([("base", [])])
    control.solve()
    control.solve()
#end.
{ a }.
