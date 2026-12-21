package ipj;

import java.io.InvalidClassException;
import java.lang.reflect.Field;

public class SharedFieldRedirectTest {
	static class Fields extends Shared {
		static Object ignoredStatic = new Object();
		static byte ignoredStaticByte;

		byte b;
		short s;
		int i;
		long l;

		Fields() throws InvalidClassException {
			super(Fields.class);
		}

		Fields(String name) throws InvalidClassException {
			super(name, Fields.class);
		}

		int fusedGet() { return i; }
		void fusedPut(int value) { i = value; }

		void setAll(byte b, short s, int i, long l) {
			this.b = b;
			this.s = s;
			this.i = i;
			this.l = l;
		}

		void checkAll(byte b, short s, int i, long l) {
			if (this.b != b || this.s != s || this.i != i || this.l != l) {
				throw new AssertionError("field mismatch");
			}
		}
	}

	static class Child extends Fields {
		int x;

		Child() throws InvalidClassException {
			super();
		}
	}

	static class HasObject extends Shared {
		Object x;
		HasObject() throws InvalidClassException { super(HasObject.class); }
	}

	static class HasBoolean extends Shared {
		boolean x;
		HasBoolean() throws InvalidClassException { super(HasBoolean.class); }
	}

	static class HasChar extends Shared {
		char x;
		HasChar() throws InvalidClassException { super(HasChar.class); }
	}

	static class HasFloat extends Shared {
		float x;
		HasFloat() throws InvalidClassException { super(HasFloat.class); }
	}

	static class HasDouble extends Shared {
		double x;
		HasDouble() throws InvalidClassException { super(HasDouble.class); }
	}

	static class HasVolatile extends Shared {
		volatile int x;
		HasVolatile() throws InvalidClassException { super(HasVolatile.class); }
	}

	private static sun.misc.Unsafe unsafe;

	static {
		try {
			Field f = sun.misc.Unsafe.class.getDeclaredField("theUnsafe");
			f.setAccessible(true);
			unsafe = (sun.misc.Unsafe)f.get(null);
		} catch (Exception e) {
			throw new ExceptionInInitializerError(e);
		}
	}

	private static long handleOf(Shared object) throws Exception {
		Field f = Shared.class.getDeclaredField("handle");
		f.setAccessible(true);
		return f.getLong(object);
	}

	private static void check(boolean condition, String message) {
		if (!condition) {
			throw new AssertionError(message);
		}
	}

	private static void expectInvalid(Class<?> type) throws Exception {
		try {
			type.getDeclaredConstructor().newInstance();
			throw new AssertionError("expected InvalidClassException for " + type);
		} catch (java.lang.reflect.InvocationTargetException e) {
			check(e.getCause() instanceof InvalidClassException,
				"expected InvalidClassException for " + type + ", got " + e.getCause());
		}
	}

	private static void testLayoutAndNativeMemory() throws Exception {
		Fields f = new Fields();
		long handle = handleOf(f);
		long base = Math.abs(handle);

		f.setAll((byte)0x7f, (short)0x1234, 0x11223344, 0x1122334455667788L);
		f.checkAll((byte)0x7f, (short)0x1234, 0x11223344, 0x1122334455667788L);

		check(unsafe.getByte(base) == 0x7f, "byte must be stored in native memory at offset 0");
		check(unsafe.getShort(base + 2) == 0x1234, "short must be stored at offset 2");
		check(unsafe.getInt(base + 4) == 0x11223344, "int must be stored at offset 4");
		check(unsafe.getLong(base + 8) == 0x1122334455667788L,
			"long must be stored at offset 8");

		unsafe.putByte(base, (byte)-7);
		unsafe.putShort(base + 2, (short)-1234);
		unsafe.putInt(base + 4, -0x11223344);
		unsafe.putLong(base + 8, 0x7766554433221100L);
		f.checkAll((byte)-7, (short)-1234, -0x11223344, 0x7766554433221100L);

		for (int n = 0; n < 20; n++) {
			f.setAll((byte)n, (short)(n + 1), n + 2, n + 3L);
			f.checkAll((byte)n, (short)(n + 1), n + 2, n + 3L);
			f.fusedPut(n * 3);
			int fused = f.fusedGet();
			int raw = unsafe.getInt(base + 4);
			check(fused == n * 3 && raw == n * 3,
				"fused access mismatch at n=" + n + ": fused=" + fused + ", raw=" + raw);
		}

		check(!f.isNew(), "anonymous allocation must have a positive handle");
		f.close();
	}

	private static void testSharedHandleStaysInHeap() throws Exception {
		String name = "ipj-zero-" + ProcessHandle.current().pid() + "-" + System.nanoTime();
		try (Fields first = new Fields(name); Fields second = new Fields(name)) {
			check(first.isNew(), "first named region must be new");
			check(!second.isNew(), "second named region must be existing");

			first.setAll((byte)11, (short)22, 33, 44L);
			second.checkAll((byte)11, (short)22, 33, 44L);
			second.setAll((byte)55, (short)66, 77, 88L);
			first.checkAll((byte)55, (short)66, 77, 88L);

			check(handleOf(first) < 0, "new region must have negative handle");
			check(handleOf(second) > 0, "existing region must have positive handle");
		}
	}

	private static void testIndirectSubclassStaysInHeap() throws Exception {
		Child child = new Child();
		child.x = 42;
		long base = Math.abs(handleOf(child));
		unsafe.putInt(base + 4, 0x55667788);
		check(child.x == 42, "indirect subclass field must stay in heap");
		child.close();
	}

	private static void testNullHandle() throws Exception {
		Fields f = new Fields();
		Field handle = Shared.class.getDeclaredField("handle");
		handle.setAccessible(true);
		handle.setLong(f, 0L);
		try {
			int ignored = f.i;
			throw new AssertionError("expected IllegalStateException, got " + ignored);
		} catch (IllegalStateException expected) {
			// expected
		}
		try {
			int ignored = f.fusedGet();
			throw new AssertionError("expected IllegalStateException, got " + ignored);
		} catch (IllegalStateException expected) {
			// expected
		}
		try {
			f.fusedPut(5);
			throw new AssertionError("expected IllegalStateException");
		} catch (IllegalStateException expected) {
			// expected
		}
	}

	public static void main(String[] args) throws Exception {
		testLayoutAndNativeMemory();
		testSharedHandleStaysInHeap();
		testIndirectSubclassStaysInHeap();
		testNullHandle();

		expectInvalid(HasObject.class);
		expectInvalid(HasBoolean.class);
		expectInvalid(HasChar.class);
		expectInvalid(HasFloat.class);
		expectInvalid(HasDouble.class);
		expectInvalid(HasVolatile.class);

		System.out.println("SharedFieldRedirectTest: OK");
	}
}
