using System;
using System.Linq;
using Nikki.Core;
using Nikki.Support.Underground1;

internal static class DumpWheelHardpoints
{
    private static void Dump(object car, string label)
    {
        var t = car.GetType();
        object Get(string name) => t.GetProperty(name)?.GetValue(car);
        Console.WriteLine($"--- {label} ---");
        Console.WriteLine($"WheelOuterRadius={Get("WheelOuterRadius")} WheelInnerRadiusMin={Get("WheelInnerRadiusMin")} WheelInnerRadiusMax={Get("WheelInnerRadiusMax")}");
        Console.WriteLine($"HeadlightPosition X={Get("HeadlightPositionX")} Y={Get("HeadlightPositionY")} Z={Get("HeadlightPositionZ")} W={Get("HeadlightPositionW")}");
        Console.WriteLine($"AerodynamicsForce X={Get("AerodynamicsForceX")} Y={Get("AerodynamicsForceY")} Z={Get("AerodynamicsForceZ")} W={Get("AerodynamicsForceW")}");
        foreach (var wheelProp in new[] { "WHEEL_FRONT_LEFT", "WHEEL_FRONT_RIGHT", "WHEEL_REAR_LEFT", "WHEEL_REAR_RIGHT" })
        {
            var wheel = Get(wheelProp);
            if (wheel == null) { Console.WriteLine($"{wheelProp}: null"); continue; }
            var wt = wheel.GetType();
            object W(string name) => wt.GetProperty(name)?.GetValue(wheel);
            Console.WriteLine($"{wheelProp}: XValue={W("XValue")} YValue={W("YValue")} Diameter={W("Diameter")} WideBodyYValue={W("WideBodyYValue")} RideHeight={W("RideHeight")} Springs={W("Springs")} TireSkidWidth={W("TireSkidWidth")} UnknownVal={W("UnknownVal")}");
        }
    }

    private static void Main(string[] args)
    {
        // args: GlobalB.lzc, car collection name 1, car collection name 2, ...
        var db = new Datamap();
        db.Load(new Options(args[0]));
        for (int i = 1; i < args.Length; i++)
        {
            var car = db.CarTypeInfos.FirstOrDefault(c => c.CollectionName.Equals(args[i], StringComparison.OrdinalIgnoreCase));
            if (car == null) { Console.WriteLine($"{args[i]}: NOT FOUND"); continue; }
            Dump(car, args[i]);
        }
    }
}
