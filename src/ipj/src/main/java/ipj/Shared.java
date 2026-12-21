package ipj;

import java.io.InvalidClassException;
import java.lang.reflect.Field;
import java.lang.reflect.Modifier;
import java.util.Map;

public class Shared implements AutoCloseable {
	private static final Map<Class<?>, Integer> CLASS_SIZES = Map.of(
		Byte.class, 1,
		Short.class, 2,
		Integer.class, 4,
		Long.class, 8);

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
		int size = 0;
		for (final var field : heir.getDeclaredFields()) {
			if (Modifier.isStatic(field.getModifiers()))
				size += sizeof(field);
		}
		return size;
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
