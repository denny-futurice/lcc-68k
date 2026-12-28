int main(int argc) {
	int retval;
	
	switch (argc) {
	case 0:
	case 1:
		retval = 1;
		break;
	case 2:
	  retval = 0;
		break;
	case 3:
	  retval = 0;
		break;
	default:
	  retval = 1;		
		break;
	}
	return retval;	
}
