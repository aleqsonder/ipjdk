package ipj;

import java.io.InvalidClassException;
import java.lang.reflect.Field;
import java.lang.reflect.Modifier;
import java.util.Map;

public class Shared implements AutoCloseable {
	static {
		System.loadLibrary("ipjshmem");
	}

	private static final Map<Class<?>, Integer> CLASS_SIZES = Map.of(
		byte.class, 1,
		short.class, 2,
		int.class, 4,
		long.class, 8);

	private long handle;

	protected <Heir extends Shared>
	Shared(String name, Class<Heir> heir)
	throws InvalidClassException {
		handle = provide(name, sizeof(heir));
		if (handle == 0)
			throw new OutOfMemoryError();
	}

	protected <Heir extends Shared>
	Shared(Class<Heir> heir)
	throws InvalidClassException {
		handle = alloc(sizeof(heir));
		if (handle == 0)
			throw new OutOfMemoryError();
	}

	private static <Heir extends Shared>
	int sizeof(Class<Heir> heir)
	throws InvalidClassException {
		int offset = 0;
		for (final var field : heir.getDeclaredFields()) {
			final var modifiers = field.getModifiers();
			if (Modifier.isStatic(modifiers))
				continue;
			if (Modifier.isVolatile(modifiers))
				throw new InvalidClassException(
					"volatile field " + field.getName());

			final var size = sizeof(field);
			offset = (offset + size - 1) & -size;
			offset += size;
		}
		return (offset + 7) & -8;
	}

	private static int sizeof(Field field)
	throws InvalidClassException {
		final var type = field.getType();

		if (type.isPrimitive()) {
			final var size = CLASS_SIZES.get(type);
			if (size != null)
				return size;
		}

		throw new InvalidClassException(type.getName());
	}

	@Override
	public void close() throws Exception {
		release(getPtr());
	}

	public boolean isNew() { return handle < 0; }
	private long getPtr() { return Math.abs(handle); }

	private static native long provide(String name, int size);
	private static native long alloc(int size);
	private static native void release(long ptr);
}
