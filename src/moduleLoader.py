import importlib
import inspect
import pkgutil

class ModuleLoader:
    def __init__(self, package="src.modules"):
        self.package = package
        self.modules = {}
        self.functions = {}

    def load_all(self):
        package = importlib.import_module(self.package)
        for _, name, _ in pkgutil.iter_modules(package.__path__):
            try:
                module = importlib.import_module(
                    f"{self.package}.{name}"
                )
                self.modules[name] = module
                for func_name, func in inspect.getmembers(
                    module, inspect.isfunction
                ):
                    if func.__module__ == module.__name__:
                        self.functions[func_name] = func
                print(f"[+] Loaded: {name}")
            except Exception as e:
                print(f"[-] Failed: {name}: {e}")
        return self.functions
    def get(self, name):
        return self.functions.get(name)
    def call(self, name, *args, **kwargs):
        func = self.get(name)
        if func is None:
            raise ValueError(f"Function '{name}' not found")
        return func(*args, **kwargs)