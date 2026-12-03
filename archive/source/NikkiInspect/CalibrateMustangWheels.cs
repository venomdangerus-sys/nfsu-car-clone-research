using System;
using System.Linq;
using Nikki.Core;
using Nikki.Support.Underground1;

// Mustang's CarTypeInfo wheel/hardpoint fields were a verbatim byte-for-byte
// clone of SENTRA's (confirmed via DumpWheelHardpoints.cs): WheelOuterRadius/
// InnerRadiusMin/Max, and all four WHEEL_* (XValue/YValue/Diameter/
// WideBodyYValue/RideHeight/Springs/TireSkidWidth) hardpoints were identical
// to Sentra's compact dimensions. This is the most likely cause of the
// crooked/offset wheel mounting the user saw after manually picking a wheel
// in Tuning (the wheel geometry itself is correct -- confirmed via
// CompareWheelSource.cs -- but its *position* comes from these fields).
// Adopts COMMODORE96's complete wheel-hardpoint set instead: a real, already
// correctly-tuned big RWD performance car already in this database, much
// closer to a Mustang's actual size class than a compact Sentra. This is an
// estimate/approximation, not a verified-exact fix -- documented as such.
internal static class CalibrateMustangWheels
{
    private static void CopyWheel(object source, object target)
    {
        var st = source.GetType();
        var tt = target.GetType();
        foreach (var name in new[] { "XValue", "YValue", "Diameter", "WideBodyYValue", "RideHeight", "Springs", "TireSkidWidth", "UnknownVal" })
        {
            var value = st.GetProperty(name).GetValue(source);
            tt.GetProperty(name).SetValue(target, value);
        }
    }

    private static void Main(string[] args)
    {
        // args: GlobalB.lzc (in place, already backed up by caller)
        var db = new Datamap();
        db.Load(new Options(args[0]));
        var mustang = db.CarTypeInfos.Single(c => c.CollectionName == "MUSTANG");
        var donor = db.CarTypeInfos.Single(c => c.CollectionName == "COMMODORE96");
        var mt = mustang.GetType();

        Console.WriteLine("BEFORE: WheelOuterRadius={0} WheelInnerRadiusMin={1} WheelInnerRadiusMax={2}",
            mt.GetProperty("WheelOuterRadius").GetValue(mustang),
            mt.GetProperty("WheelInnerRadiusMin").GetValue(mustang),
            mt.GetProperty("WheelInnerRadiusMax").GetValue(mustang));

        mt.GetProperty("WheelOuterRadius").SetValue(mustang, mt.GetProperty("WheelOuterRadius").GetValue(donor));
        mt.GetProperty("WheelInnerRadiusMin").SetValue(mustang, mt.GetProperty("WheelInnerRadiusMin").GetValue(donor));
        mt.GetProperty("WheelInnerRadiusMax").SetValue(mustang, mt.GetProperty("WheelInnerRadiusMax").GetValue(donor));

        foreach (var wheelProp in new[] { "WHEEL_FRONT_LEFT", "WHEEL_FRONT_RIGHT", "WHEEL_REAR_LEFT", "WHEEL_REAR_RIGHT" })
            CopyWheel(mt.GetProperty(wheelProp).GetValue(donor), mt.GetProperty(wheelProp).GetValue(mustang));

        Console.WriteLine("AFTER: WheelOuterRadius={0} WheelInnerRadiusMin={1} WheelInnerRadiusMax={2}",
            mt.GetProperty("WheelOuterRadius").GetValue(mustang),
            mt.GetProperty("WheelInnerRadiusMin").GetValue(mustang),
            mt.GetProperty("WheelInnerRadiusMax").GetValue(mustang));

        db.Save(new Options(args[0]));
        Console.WriteLine("SAVED " + args[0]);

        var verify = new Datamap();
        verify.Load(new Options(args[0]));
        var m2 = verify.CarTypeInfos.Single(c => c.CollectionName == "MUSTANG");
        var m2t = m2.GetType();
        Console.WriteLine("VERIFY WheelOuterRadius={0}", m2t.GetProperty("WheelOuterRadius").GetValue(m2));
        var flw = m2t.GetProperty("WHEEL_FRONT_LEFT").GetValue(m2);
        Console.WriteLine("VERIFY WHEEL_FRONT_LEFT.XValue={0}", flw.GetType().GetProperty("XValue").GetValue(flw));
    }
}
