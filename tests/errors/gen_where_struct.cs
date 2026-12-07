class P { static T Zero<T>() where T : struct => default(T); static void Main() { string s = Zero<string>(); } }
