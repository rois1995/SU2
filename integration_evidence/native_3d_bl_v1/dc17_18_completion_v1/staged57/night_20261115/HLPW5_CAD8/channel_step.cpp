// Two independent STEP models for the flat-wall version of TestCases/adaptation/capability/bump3d.
#include <BRepPrimAPI_MakeBox.hxx>
#include <STEPControl_Writer.hxx>
#include <stdexcept>

int main() {
  for (const bool extended : {false, true}) {
    BRepPrimAPI_MakeBox box(gp_Pnt(-1.5, 0, 0), gp_Pnt(extended ? 1.52 : 1.5, 1, 1));
    STEPControl_Writer writer;
    if (writer.Transfer(box.Shape(), STEPControl_AsIs) != IFSelect_RetDone ||
        writer.Write(extended ? "extended.stp" : "exact.stp") != IFSelect_RetDone)
      throw std::runtime_error("Channel STEP write failed");
  }
}
