int add_loaned(int *a, int *b) {
  return *a + *b;
}

int main() {
	int x, y;
	x = 1;
	y = 2;
	return add_loaned(&x, &y);
}	
